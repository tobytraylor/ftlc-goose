#pragma once
#include <cstddef>
struct EmbeddedFile {const char* name;const char* data;std::size_t size;};
static constexpr char stdlib_0[]=R"GOOSE0(// Base64 (RFC 4648 §4: the standard alphabet, '=' padding; docs/stdlib.md).
//
// The alphabet is computed rather than looked up in a table, every access in
// the loops is proven in bounds, and encode and decode are `simd fn`s (spec
// §7.12): the C compiler can then vectorize them, which no x86 vector unit
// does well for table lookups, and where clang builds for x86-64 they run as
// AVX2 or AVX-512 code on a CPU that has it.

namespace base64;

import std;

// What `value` gives for a byte outside the alphabet.
let INVALID: u8 = 255;

// The character of a 6-bit value (RFC 4648, table 1): an offset added to
// it, chosen by range. Unsigned arithmetic wraps, so the last three, which
// are negative, are written modulo 256.
fn symbol(b: u8) -> u8 {
    var d: u8 = 'A';
    if b >= 26 { d = 'a' - 26; }
    if b >= 52 { d = 252; }             // '0' - 52
    if b == 62 { d = 237; }             // '+' - 62
    if b == 63 { d = 240; }             // '/' - 63
    return b + d;
}

// The 6-bit value of a character, INVALID for anything else. A range test
// is one wrapping subtraction and compare.
fn value(c: u8) -> u8 {
    var v = INVALID;
    if c - 'A' < 26 { v = c - 'A'; }
    if c - 'a' < 26 { v = c - 'a' + 26; }
    if c - '0' < 10 { v = c - '0' + 52; }
    if c == '+' { v = 62; }
    if c == '/' { v = 63; }
    return v;
}

// Appends the text of `src` to `out`: four characters for every three bytes,
// the last group padded with '='.
simd fn encode(out: u8[>..]&, src: const u8[:]) {
    let start = out.len;
    out.resize(start + (src.len + 2) / 3 * 4, 0);
    let dst = out[start..];
    var s = src;
    var d = dst;
    // d always has room for the rest of s; testing it as well lets the
    // compiler see that every store is in bounds.
    while s.len >= 3 && d.len >= 4 {
        d[0] = symbol(s[0] >> 2);
        d[1] = symbol((s[0] & 3) << 4 | s[1] >> 4);
        d[2] = symbol((s[1] & 15) << 2 | s[2] >> 6);
        d[3] = symbol(s[2] & 63);
        s = s[3..];
        d = d[4..];
    }
    if s.len > 0 && d.len >= 4 {
        let s1: u8 = if s.len == 2 { s[1] } else { 0 };
        d[0] = symbol(s[0] >> 2);
        d[1] = symbol((s[0] & 3) << 4 | s1 >> 4);
        d[2] = if s.len == 2 { symbol((s1 & 15) << 2) } else { '=' };
        d[3] = '=';
    }
}

// Appends the bytes `src` encodes to `out`, and returns whether `src` is
// valid base64: whole groups of four alphabet characters, the last of which
// may end in one or two '='. Invalid input leaves `out` as it was.
simd fn decode(out: u8[>..]&, src: const u8[:]) -> bool {
    if src.len % 4 != 0 { return false; }
    var padding = 0;
    if src.len > 0 && src[src.len - 1] == '=' {
        padding = if src[src.len - 2] == '=' { 2 } else { 1 };
    }
    let body = src[..src.len - (if padding > 0 { 4 } else { 0 })];
    let start = out.len;
    out.resize(start + body.len / 4 * 3 + (if padding > 0 { 3 - padding } else { 0 }), 0);
    let dst = out[start..];
    var s = body;
    var o = dst;
    // Validity is accumulated rather than tested per group, which keeps the
    // loop free of exits: values fit in six bits, so only an INVALID among
    // them ORs to INVALID.
    var seen: u8 = 0;
    while s.len >= 4 && o.len >= 3 {
        let a = value(s[0]);
        let b = value(s[1]);
        let c = value(s[2]);
        let d = value(s[3]);
        seen |= a | b | c | d;
        o[0] = a << 2 | b >> 4;
        o[1] = b << 4 | c >> 2;
        o[2] = c << 6 | d;
        s = s[4..];
        o = o[3..];
    }
    var valid = seen != INVALID;
    if valid && padding > 0 {
        let tail = src[body.len..];
        let a = value(tail[0]);
        let b = value(tail[1]);
        let c = if padding == 1 { value(tail[2]) } else { 0 };
        if (a | b | c) == INVALID {
            valid = false;
        } else if o.len >= 1 {
            o[0] = a << 2 | b >> 4;
            if padding == 1 && o.len >= 2 { o[1] = b << 4 | c >> 2; }
        }
    }
    if !valid { out.resize(start); }
    return valid;
}
)GOOSE0";
static constexpr char stdlib_1[]=R"GOOSE1(// Checked reads and appending writes of external binary formats, independent
// of from_bytes' image format. Slices and names borrow the input; no read
// allocates or copies bytes.
namespace binary;
import std;

// Negative offsets/sizes wrap above every valid slice length. Check the
// offset before subtracting, so even extreme inputs cannot wrap the range.
fn range_ok(data: const u8[:], at: i64, size: i64) -> bool {
    let start = at as! u64;
    start <= data.len as u64 && (size as! u64) <= data.len as u64 - start
}

// Offset reads return zero/an empty slice and false on an invalid range.
fn read_bytes(data: const u8[:], at: i64, size: i64) -> const u8[:], bool {
    if !range_ok(data, at, size) { return data[..0], false; }
    return data[at..at + size], true;
}
// Little- and big-endian values at an offset the caller has checked.
fn u16le(data: const u8[:], at: i64) -> u16 { data[at] | (data[at + 1] as u16 << 8) }
fn u32le(data: const u8[:], at: i64) -> u32 { u16le(data, at) | (u16le(data, at + 2) as u32 << 16) }
fn u64le(data: const u8[:], at: i64) -> u64 { u32le(data, at) | (u32le(data, at + 4) as u64 << 32) }
fn u16be(data: const u8[:], at: i64) -> u16 { (data[at] as u16 << 8) | data[at + 1] }
fn u32be(data: const u8[:], at: i64) -> u32 { (u16be(data, at) as u32 << 16) | u16be(data, at + 2) }
fn u64be(data: const u8[:], at: i64) -> u64 { (u32be(data, at) as u64 << 32) | u32be(data, at + 4) }

// Floats keep their bits exactly, NaN payloads included.
extern fn f32_of_bits(bits: u32) -> f32 = "gs_f32_from_bits";
extern fn f64_of_bits(bits: u64) -> f64 = "gs_f64_from_bits";
extern fn bits_of_f32(v: f32) -> u32 = "gs_f32_to_bits";
extern fn bits_of_f64(v: f64) -> u64 = "gs_f64_to_bits";

fn read_u8(data: const u8[:], at: i64) -> u8, bool {
    if !range_ok(data, at, 1) { return 0, false; }
    return data[at], true;
}
fn read_i8(data: const u8[:], at: i64) -> i8, bool {
    let value, ok = read_u8(data, at);
    return value as! i8, ok;
}
fn read_u16le(data: const u8[:], at: i64) -> u16, bool {
    if !range_ok(data, at, 2) { return 0, false; }
    return u16le(data, at), true;
}
fn read_i16le(data: const u8[:], at: i64) -> i16, bool {
    let value, ok = read_u16le(data, at);
    return value as! i16, ok;
}
fn read_u32le(data: const u8[:], at: i64) -> u32, bool {
    if !range_ok(data, at, 4) { return 0, false; }
    return u32le(data, at), true;
}
fn read_i32le(data: const u8[:], at: i64) -> i32, bool {
    let value, ok = read_u32le(data, at);
    return value as! i32, ok;
}
fn read_u64le(data: const u8[:], at: i64) -> u64, bool {
    if !range_ok(data, at, 8) { return 0, false; }
    return u64le(data, at), true;
}
fn read_i64le(data: const u8[:], at: i64) -> i64, bool {
    let value, ok = read_u64le(data, at);
    return value as! i64, ok;
}
fn read_f32le(data: const u8[:], at: i64) -> f32, bool {
    let bits, ok = read_u32le(data, at);
    return f32_of_bits(bits), ok;
}
fn read_f64le(data: const u8[:], at: i64) -> f64, bool {
    let bits, ok = read_u64le(data, at);
    return f64_of_bits(bits), ok;
}
fn read_u16be(data: const u8[:], at: i64) -> u16, bool {
    if !range_ok(data, at, 2) { return 0, false; }
    return u16be(data, at), true;
}
fn read_i16be(data: const u8[:], at: i64) -> i16, bool {
    let value, ok = read_u16be(data, at);
    return value as! i16, ok;
}
fn read_u32be(data: const u8[:], at: i64) -> u32, bool {
    if !range_ok(data, at, 4) { return 0, false; }
    return u32be(data, at), true;
}
fn read_i32be(data: const u8[:], at: i64) -> i32, bool {
    let value, ok = read_u32be(data, at);
    return value as! i32, ok;
}
fn read_u64be(data: const u8[:], at: i64) -> u64, bool {
    if !range_ok(data, at, 8) { return 0, false; }
    return u64be(data, at), true;
}
fn read_i64be(data: const u8[:], at: i64) -> i64, bool {
    let value, ok = read_u64be(data, at);
    return value as! i64, ok;
}
fn read_f32be(data: const u8[:], at: i64) -> f32, bool {
    let bits, ok = read_u32be(data, at);
    return f32_of_bits(bits), ok;
}
fn read_f64be(data: const u8[:], at: i64) -> f64, bool {
    let bits, ok = read_u64be(data, at);
    return f64_of_bits(bits), ok;
}

// Validate the entire field, then trim at its first NUL (or keep the full
// width if none). These are bytes: no encoding or padding validation is done.
fn read_name(data: const u8[:], at: i64, width: i64) -> const u8[:], bool {
    let field, ok = read_bytes(data, at, width);
    if !ok { return field, false; }
    var size = 0;
    while size < field.len && field[size] != 0 { size++; }
    return field[..size], true;
}

// Every read returns its own success flag. Failures leave pos unchanged, so
// callers may try another read. A name consumes its entire field width.
struct Reader { data: const u8[:], pos: i64 }
fn reader(data: const u8[:]) -> Reader { Reader { data, 0 } }

fn read_bytes(r: Reader&, size: i64) -> const u8[:], bool {
    let data, ok = read_bytes(r.data, r.pos, size);
    if ok { r.pos += size; }
    return data, ok;
}
// Advances pos past a successful read of size bytes.
fn advance(r: Reader&, ok: bool, size: i64) -> bool {
    if ok { r.pos += size; }
    return ok;
}
fn read_u8(r: Reader&) -> u8, bool {
    let value, ok = read_u8(r.data, r.pos);
    return value, advance(r, ok, 1);
}
fn read_i8(r: Reader&) -> i8, bool {
    let value, ok = read_i8(r.data, r.pos);
    return value, advance(r, ok, 1);
}
fn read_u16le(r: Reader&) -> u16, bool {
    let value, ok = read_u16le(r.data, r.pos);
    return value, advance(r, ok, 2);
}
fn read_i16le(r: Reader&) -> i16, bool {
    let value, ok = read_i16le(r.data, r.pos);
    return value, advance(r, ok, 2);
}
fn read_u32le(r: Reader&) -> u32, bool {
    let value, ok = read_u32le(r.data, r.pos);
    return value, advance(r, ok, 4);
}
fn read_i32le(r: Reader&) -> i32, bool {
    let value, ok = read_i32le(r.data, r.pos);
    return value, advance(r, ok, 4);
}
fn read_u64le(r: Reader&) -> u64, bool {
    let value, ok = read_u64le(r.data, r.pos);
    return value, advance(r, ok, 8);
}
fn read_i64le(r: Reader&) -> i64, bool {
    let value, ok = read_i64le(r.data, r.pos);
    return value, advance(r, ok, 8);
}
fn read_f32le(r: Reader&) -> f32, bool {
    let value, ok = read_f32le(r.data, r.pos);
    return value, advance(r, ok, 4);
}
fn read_f64le(r: Reader&) -> f64, bool {
    let value, ok = read_f64le(r.data, r.pos);
    return value, advance(r, ok, 8);
}
fn read_u16be(r: Reader&) -> u16, bool {
    let value, ok = read_u16be(r.data, r.pos);
    return value, advance(r, ok, 2);
}
fn read_i16be(r: Reader&) -> i16, bool {
    let value, ok = read_i16be(r.data, r.pos);
    return value, advance(r, ok, 2);
}
fn read_u32be(r: Reader&) -> u32, bool {
    let value, ok = read_u32be(r.data, r.pos);
    return value, advance(r, ok, 4);
}
fn read_i32be(r: Reader&) -> i32, bool {
    let value, ok = read_i32be(r.data, r.pos);
    return value, advance(r, ok, 4);
}
fn read_u64be(r: Reader&) -> u64, bool {
    let value, ok = read_u64be(r.data, r.pos);
    return value, advance(r, ok, 8);
}
fn read_i64be(r: Reader&) -> i64, bool {
    let value, ok = read_i64be(r.data, r.pos);
    return value, advance(r, ok, 8);
}
fn read_f32be(r: Reader&) -> f32, bool {
    let value, ok = read_f32be(r.data, r.pos);
    return value, advance(r, ok, 4);
}
fn read_f64be(r: Reader&) -> f64, bool {
    let value, ok = read_f64be(r.data, r.pos);
    return value, advance(r, ok, 8);
}
fn read_name(r: Reader&, width: i64) -> const u8[:], bool {
    let name, ok = read_name(r.data, r.pos, width);
    if ok { r.pos += width; }
    return name, ok;
}
fn skip(r: Reader&, size: i64) -> bool {
    if !range_ok(r.data, r.pos, size) { return false; }
    r.pos += size;
    return true;
}

// Consumes size bytes from the parent; the child's position starts at zero.
// On failure, returns an empty reader and leaves the parent in place.
fn subreader(r: Reader&, size: i64) -> Reader, bool {
    let data, ok = read_bytes(r, size);
    return reader(data), ok;
}

// Writes append to out, the inverse of the reads: the le writes put the least
// significant byte first, the be writes the most significant.
fn write_u8(out: u8[>..]&, v: u8) { out.push(v); }
fn write_i8(out: u8[>..]&, v: i8) { out.push(v as! u8); }
fn write_u16le(out: u8[>..]&, v: u16) {
    out.push(v as! u8);
    out.push((v >> 8) as! u8);
}
fn write_i16le(out: u8[>..]&, v: i16) { write_u16le(out, v as! u16); }
fn write_u32le(out: u8[>..]&, v: u32) {
    write_u16le(out, v as! u16);
    write_u16le(out, (v >> 16) as! u16);
}
fn write_i32le(out: u8[>..]&, v: i32) { write_u32le(out, v as! u32); }
fn write_u64le(out: u8[>..]&, v: u64) {
    write_u32le(out, v as! u32);
    write_u32le(out, (v >> 32) as! u32);
}
fn write_i64le(out: u8[>..]&, v: i64) { write_u64le(out, v as! u64); }
fn write_f32le(out: u8[>..]&, v: f32) { write_u32le(out, bits_of_f32(v)); }
fn write_f64le(out: u8[>..]&, v: f64) { write_u64le(out, bits_of_f64(v)); }
fn write_u16be(out: u8[>..]&, v: u16) {
    out.push((v >> 8) as! u8);
    out.push(v as! u8);
}
fn write_i16be(out: u8[>..]&, v: i16) { write_u16be(out, v as! u16); }
fn write_u32be(out: u8[>..]&, v: u32) {
    write_u16be(out, (v >> 16) as! u16);
    write_u16be(out, v as! u16);
}
fn write_i32be(out: u8[>..]&, v: i32) { write_u32be(out, v as! u32); }
fn write_u64be(out: u8[>..]&, v: u64) {
    write_u32be(out, (v >> 32) as! u32);
    write_u32be(out, v as! u32);
}
fn write_i64be(out: u8[>..]&, v: i64) { write_u64be(out, v as! u64); }
fn write_f32be(out: u8[>..]&, v: f32) { write_u32be(out, bits_of_f32(v)); }
fn write_f64be(out: u8[>..]&, v: f64) { write_u64be(out, bits_of_f64(v)); }
)GOOSE1";
static constexpr char stdlib_2[]=R"GOOSE2(// Comma-separated values as RFC 4180 defines them (docs/stdlib.md): a
// reader that hands each record's fields to a block as slices of the text,
// and the quoting a writer needs.

namespace csv;

import std;

// F(fields) for each record of `text`, in order: `fields` holds the
// record's fields, each a slice into the text, so nothing is copied. A
// quoted field comes without its surrounding quotes and with any doubled
// quotes inside left doubled; it may hold separators, quotes and line
// breaks. Records end at LF or CRLF, a final line break being optional. A
// header is a record like any other.
//
// Returns false at the first malformed record, which F does not see: a
// quote in a field that is not quoted, a quoted field with no closing
// quote, or anything but a separator or a line break after a closing quote.
fn each_record<F>(text: const u8[:], sep: u8 = ',') -> bool {
    assert(sep != '"' && sep != '\n' && sep != '\r');
    var fields: (const u8[:])[>..] = [];
    var pos = 0;
    while pos < text.len {
        fields.clear();
        loop {
            if pos < text.len && text[pos] == '"' {
                pos++;
                let start = pos;
                loop {
                    guard pos < text.len else { return false; }
                    if text[pos] == '"' {
                        if pos + 1 < text.len && text[pos + 1] == '"' { pos += 2; continue; }
                        break;
                    }
                    pos++;
                }
                fields.push(text[start..pos]);
                pos++;
                if pos + 1 < text.len && text[pos] == '\r' && text[pos + 1] == '\n' { pos++; }
                guard pos >= text.len || text[pos] == sep || text[pos] == '\n' else { return false; }
            } else {
                let start = pos;
                while pos < text.len && text[pos] != sep && text[pos] != '\n' && text[pos] != '"' { pos++; }
                guard pos >= text.len || text[pos] != '"' else { return false; }
                let crlf = pos > start && pos < text.len && text[pos] == '\n' && text[pos - 1] == '\r';
                fields.push(text[start..if crlf { pos - 1 } else { pos }]);
            }
            if pos >= text.len { break; }
            let c = text[pos];
            pos++;
            if c != sep { break; }
        }
        F(fields[..]);
    }
    return true;
}

// Appends `s` as a field: as it is, or quoted with its quotes doubled where
// it holds the separator, a quote or a line break.
fn format_field(out: u8[>..]&, s: u8[:], sep: u8 = ',') {
    var plain = true;
    for c in s {
        if c == sep || c == '"' || c == '\n' || c == '\r' { plain = false; break; }
    }
    if plain { out.append(s); return; }
    out.push('"');
    format_replaced(out, s, "\"", "\"\"");
    out.push('"');
}
)GOOSE2";
static constexpr char stdlib_3[]=R"GOOSE3(// The Goose standard library: `dictionary` (docs/stdlib.md).
// Open addressing with linear probing over a power-of-two slot array,
// hash(key) & mask, backward-shift deletion (no tombstones). Keys and
// values are fixed-size; strings are keyed as u8[:] slices into text the
// caller owns, or as inline u8[..k]. A user key type provides
// `fn hash(k: key) -> u64` (and `==`), in its own namespace or the global
// one: `key.hash()` looks in the key type's namespace first (spec §11.1).
// A reference value is an optional one, plain or `in pool`: new slots hold
// default<V>(), which a non-optional reference has none of.
//
// Each slot keeps a tag: 0 when the slot is unused, else the low 31 bits of
// the key's hash with bit 31 set. A probe compares keys only where the tags
// agree, and while the table has at most 2^31 slots the tag holds the home
// slot, so growth and removal never hash a key again (a larger table hashes
// the keys it moves). The table doubles in place at 2/3 load.
//
// The slot array is grow-shrink so that growth can resize it in place
// through a reference (spec §5.2); as a consequence a reference obtained
// from get/get_or_insert, or a binder inside each, may not be in scope at
// the next insert, update, remove or clear (the checker says so).

import std;

struct dictionary_slot<K, V> { key: K, val: V, tag: u32 }
struct dictionary<K, V> { count: i64 = 0, slots: dictionary_slot<K, V>[>..<] = [] }

fn dict_tag(h: u64) -> u32 { (h as! u32) | 2147483648 }

// The slot holding key, or -1.
fn dict_probe<K, V>(d: dictionary<K, V>&, key: K) -> i64 {
    if d.count == 0 { return -1; }
    let h = key.hash();
    let tag = dict_tag(h);
    let mask = d.slots.len - 1;
    var i = (h & (mask as u64)) as i64;
    loop {
        let t = d.slots[i].tag;
        if t == tag {
            if d.slots[i].key == key { return i; }
        } else if t == 0 {
            return -1;
        }
        i = (i + 1) & mask;
    }
}

// The slot holding key, or else the unused slot where it goes, for a table
// that has one.
fn dict_slot<K, V>(d: dictionary<K, V>&, key: K, h: u64) -> i64 {
    let tag = dict_tag(h);
    let mask = d.slots.len - 1;
    var i = (h & (mask as u64)) as i64;
    loop {
        let t = d.slots[i].tag;
        if t == tag {
            if d.slots[i].key == key { return i; }
        } else if t == 0 {
            return i;
        }
        i = (i + 1) & mask;
    }
}

// Room for one more entry: the table starts at 8 slots and doubles at 2/3
// load. With its two calls dict_grow stays a function of its own rather than
// being inlined into each caller, which keeps the callers small, and the
// stack top that resize fills through stays in a register there
// (docs/implementation.md §6.10).
fn dict_room<K, V>(d: dictionary<K, V>&) {
    if d.slots.len == 0 {
        dict_grow(d, 8);
    } else if (d.count + 1) * 3 > d.slots.len * 2 {
        dict_grow(d, d.slots.len * 2);
    }
}

// Grows the table to cap slots, a power of two above its length, in place:
// the new slots start unused, and every entry is re-placed by a walk over the
// old slots in cyclic order from just after an unused one. Each entry then
// lands within a run of slots that have all been walked already, so no
// entry yet to be moved ever lies on a moved entry's probe path.
fn dict_grow<K, V>(d: dictionary<K, V>&, cap: i64) {
    let old = d.slots.len;
    d.slots.resize(cap, dictionary_slot<K, V> { default<K>(), default<V>(), 0 });
    if d.count == 0 { return; }
    let mask = cap - 1;
    var s = 0;
    while d.slots[s].tag != 0 { s += 1; }
    for k in 1..old {
        var p = s + k;
        if p >= old { p -= old; }
        let t = d.slots[p].tag;
        if t != 0 {
            var q = (t as i64) & mask;
            if mask >= 2147483648 { q = (d.slots[p].key.hash() & (mask as u64)) as i64; }
            let e = d.slots[p];
            d.slots[p].tag = 0;
            while d.slots[q].tag != 0 { q = (q + 1) & mask; }
            d.slots[q] = e;
        }
    }
}

// A reference to the value for key, or null.
fn get<K, V>(d: dictionary<K, V>&, key: K) -> V? {
    let i = dict_probe(d, key);
    if i < 0 { return null; }
    return d.slots[i].val;
}

fn contains<K, V>(d: dictionary<K, V>&, key: K) -> bool { dict_probe(d, key) >= 0 }

// Sets key to val; true if the key was new. Like get_or_insert and update,
// it makes room for the key before the one walk that finds it or the unused
// slot where it goes.
fn insert<K, V>(d: dictionary<K, V>&, key: K, val: V) -> bool {
    dict_room(d);
    let h = key.hash();
    let i = dict_slot(d, key, h);
    if d.slots[i].tag != 0 {
        // The whole slot, since `=` into a reference V would write its
        // pointee (§3.8); the stored key stays.
        d.slots[i] = dictionary_slot<K, V> { d.slots[i].key, val, d.slots[i].tag };
        return false;
    }
    d.slots[i] = dictionary_slot<K, V> { key, val, dict_tag(h) };
    d.count += 1;
    return true;
}

// The value for key, inserted as v0 first if absent.
fn get_or_insert<K, V>(d: dictionary<K, V>&, key: K, v0: V) -> V& {
    dict_room(d);
    let h = key.hash();
    let i = dict_slot(d, key, h);
    if d.slots[i].tag == 0 {
        d.slots[i] = dictionary_slot<K, V> { key, v0, dict_tag(h) };
        d.count += 1;
    }
    return d.slots[i].val;
}

// F(val&) on the value for key, inserted as v0 first if absent.
fn update<K, V, F>(d: dictionary<K, V>&, key: K, v0: V) {
    dict_room(d);
    let h = key.hash();
    let i = dict_slot(d, key, h);
    if d.slots[i].tag == 0 {
        d.slots[i] = dictionary_slot<K, V> { key, v0, dict_tag(h) };
        d.count += 1;
    }
    F(&d.slots[i].val);
}

// Removes key; true if it was there.
fn remove<K, V>(d: dictionary<K, V>&, key: K) -> bool {
    var i = dict_probe(d, key);
    if i < 0 { return false; }
    let mask = d.slots.len - 1;
    var j = i;
    loop {
        j = (j + 1) & mask;
        let t = d.slots[j].tag;
        if t == 0 { break; }
        var h = (t as i64) & mask;
        if mask >= 2147483648 { h = (d.slots[j].key.hash() & (mask as u64)) as i64; }
        // An entry whose home is not in the cyclic range (i, j] can move up
        // into the hole without leaving its probe sequence.
        if ((j - h) & mask) >= ((j - i) & mask) {
            d.slots[i] = d.slots[j];
            i = j;
        }
    }
    d.slots[i] = dictionary_slot<K, V> { default<K>(), default<V>(), 0 };
    d.count -= 1;
    return true;
}

fn clear<K, V>(d: dictionary<K, V>&) {
    for &s in d.slots { s.tag = 0; }
    d.count = 0;
}

// Room for n entries without growing.
fn reserve<K, V>(d: dictionary<K, V>&, n: i64) {
    let need = max(next_pow2((n * 3 + 1) / 2), 8);
    if need > d.slots.len { dict_grow(d, need); }
}

// F(key, val&) for every entry, in no particular order.
fn each<K, V, F>(d: dictionary<K, V>&) {
    for &s in d.slots { if s.tag != 0 { F(s.key, &s.val); } }
}
)GOOSE3";
static constexpr char stdlib_4[]=R"GOOSE4(// Exceptions built entirely on return ... from (docs/stdlib.md).
// Inspired by Lobster's modules/exception.lobster. See the reference for
// recursion and lifetime restrictions.
namespace exception;

// An empty array means success; a singleton owns the thrown value. This
// needs neither a default E nor a nullable reference into an exited frame.
fn handler<E, Body>() -> E[] {
    Body();
    return [];
}

// Catch runs after handler has returned, so another throw reaches the next
// enclosing handler. Iteration also works for variable-size error values.
fn try<E, Body, Catch>() {
    for error in handler<E>(Body) { Catch(error); }
}

// Discard an error, if any.
fn try<E, Body>() { handler<E>(Body); }

// Finally runs after Body completes, after Catch handles a throw, and when
// a throw or a lexical return leaves through this call: it is a defer body
// (§6.6), so it cannot leave, throw or catch, or call anything that does.
fn try<E, Body, Catch, Finally>() {
    defer Finally();
    try<E>(Body, Catch);
}

// Construct the error in handler's caller, before intermediate frames exit.
// As elsewhere in Goose, pass copy(value) for an existing non-fixed value.
// Every call path must have an enclosing handler with a compatible E.
fn throw(value) { return [value] from handler; }
)GOOSE4";
static constexpr char stdlib_5[]=R"GOOSE5(// The Goose standard library: `ffi` (docs/stdlib.md): reading memory a C
// library owns, handed back as a `u64` pointer by an extern bound from a
// shared library (spec §7.10, docs/reference.md §24). Each function copies
// into a builder the caller passes, so nothing foreign is ever a Goose
// value without a copy, and each trusts the pointer as every extern call
// trusts C: a wrong pointer or length is C's kind of error, not Goose's.
namespace ffi;

// The bytes at p up to its NUL, the NUL left out: a C string. Appends
// nothing and returns false for a null p.
extern fn cstr(p: u64, out: u8[>..]&) -> bool = "gs_ffi_cstr";
// The n bytes at p. Appends nothing and returns false for a null p.
extern fn bytes(p: u64, n: i64, out: u8[>..]&) -> bool = "gs_ffi_bytes";

// The fresh-string forms: empty for a null p.
fn cstr(p: u64) -> u8[>..] {
    var out: u8[>..] = [];
    cstr(p, out);
    return out;
}
fn bytes(p: u64, n: i64) -> u8[>..] {
    var out: u8[>..] = [];
    bytes(p, n, out);
    return out;
}
)GOOSE5";
static constexpr char stdlib_6[]=R"GOOSE6(// JSON (RFC 8259; docs/stdlib.md): a writer that appends values to a byte
// builder, a parser that builds a document tree, and a reader that parses
// straight into the caller's own types, the way a serde derive does.

namespace json;

import std;

// --- writing --------------------------------------------------------------------

// s as a JSON string: quoted, with '"', '\' and the control characters
// escaped. Most strings have none of those, and go out in one piece.
fn format_string(out: u8[>..]&, s: u8[:]) {
    out.push('"');
    if plain(s) { out.append(s); } else { format_escaped(out, s); }
    out.push('"');
}

// An object key and its colon.
fn format_key(out: u8[>..]&, key: u8[:]) {
    out.push('"');
    if plain(key) { out.append(key); } else { format_escaped(out, key); }
    out.append("\":");
}

// Whether s holds nothing a JSON string escapes.
fn plain(s: u8[:]) -> bool {
    for c in s {
        if c < 0x20 || c == '"' || c == '\\' { return false; }
    }
    return true;
}

// s with its quotes, backslashes and control characters escaped.
fn format_escaped(out: u8[>..]&, s: u8[:]) {
    var start = 0;
    for c, i in s {
        if c >= 0x20 && c != '"' && c != '\\' { continue; }
        out.append(s[start..i]);
        start = i + 1;
        if c == '"' || c == '\\' { out.push('\\'); out.push(c); }
        else if c == '\n' { out.append("\\n"); }
        else if c == '\r' { out.append("\\r"); }
        else if c == '\t' { out.append("\\t"); }
        else if c == 8 { out.append("\\b"); }
        else if c == 12 { out.append("\\f"); }
        else {
            out.append("\\u00");
            out.push("0123456789abcdef"[c >> 4]);
            out.push("0123456789abcdef"[c & 15]);
        }
    }
    out.append(s[start..]);
}

fn format_bool(out: u8[>..]&, b: bool) {
    out.append(if b { "true" } else { "false" });
}

fn format_int(out: u8[>..]&, v: i64) {
    format(out, v);
}

// The two digits of each number below 100, so that digits come out of a
// division by 100 two at a time.
let DIGIT_PAIRS = "00010203040506070809101112131415161718192021222324252627282930313233343536373839404142434445464748495051525354555657585960616263646566676869707172737475767778798081828384858687888990919293949596979899";

// v as a JSON number: the fewest significant digits that read back as v,
// laid out as serde_json's ryu lays them out: 0.5, 1.0, 123.25, 1e-7,
// 1.5e300, 0.30000000000000004. JSON has no NaN or infinity, so those are
// written as null, as serde_json writes them.
fn format_number(out: u8[>..]&, v: f64) {
    var text: u8[21] = [0; 21];
    let len, point = ryu_digits(v, text[1..]);
    guard len > 0 else { format_other(out, v); return; }
    if v < 0.0 { out.push('-'); }
    lay_out(out, text, len, point);
}

// format_number for v outside ryu_digits' range: the runtime's shortest
// digits, found exactly in big integers, laid out as the others. It is
// called from a guard's else only, which keeps it out of line, off
// format_number's fast path.
fn format_other(out: u8[>..]&, v: f64) {
    if v != v || v - v != 0.0 { out.append("null"); return; }
    if v == 0.0 { out.append(if 1.0 / v < 0.0 { "-0.0" } else { "0.0" }); return; }
    var text: u8[21] = [0; 21];
    var point = 0;
    let len = float_text::shortest_digits(abs(v), text[1..18], point);
    if v < 0.0 { out.push('-'); }
    lay_out(out, text, len, point);
}

// The number 0.d1 d2 ... dlen * 10^point as format_number writes it, the
// digits in text[1..len + 1]: one place in, so that a point can go in front
// of the fraction by moving the digits before it, nearly always one to
// three, out.
inline fn lay_out(out: u8[>..]&, text: u8[21]&, digits: i64, point: i64) {
    var len = digits;
    while text[len] == '0' { len--; }
    if point > 0 && point < len {
        for i in point { text[i] = text[i + 1]; }
        text[point] = '.';
        out.append(text[..len + 1]);
        return;
    }
    let d = text[1..len + 1];
    if point >= len && point <= 16 {
        out.append(d);
        for i in point - len { out.push('0'); }
        out.append(".0");
    } else if point > -5 && point <= 0 {
        out.append("0.");
        for i in -point { out.push('0'); }
        out.append(d);
    } else {
        out.push(d[0]);
        if len > 1 {
            out.push('.');
            out.append(d[1..]);
        }
        out.push('e');
        format_int(out, point - 1);
    }
}

// The digits of the shortest form of |x| into out, with their count and
// the power of ten they are a fraction of, as format_number takes them; a
// count of 0 for |x| outside about [1e-10, 2^51], NaN and the infinities
// included, which format_number handles otherwise. This is ryu's digit
// loop, run on exact values instead of ryu's tables: with |x| = m * 2^-sh
// and k chosen to give |x| * 10^k 18 or 19 digits, |x| * 10^k and the
// bounds of the interval that reads back as x, half an ulp either side (a
// quarter below a power of two), are 4m * 5^k and 2 * 5^k apart in units of
// 2^(k - sh - 2): 128-bit integers, which shifted right give ryu's vr, vp
// and vm, and the bits shifted out whether each is exact. The range is where
// 5^k fits a u64 and the shift is within one.
inline fn ryu_digits(x: f64, out: u8[:]) -> i64, i64 {
    let b = float_text::bits_of(x);
    let be = ((b >> 52) & 0x7FF) as! i64;
    let frac = b & 0xFFFFFFFFFFFFF;
    let k = 17 - (((be - 1023) * 78913) >> 18);     // 17 - floor(log10(2^(be - 1023)))
    let t = 1077 - be - k;                          // sh + 2 - k, sh = 1075 - be
    guard k >= 0 && k <= 27 && t >= 1 && t <= 63 else { return 0, 0; }
    let m = frac | 0x10000000000000;
    let even = (m & 1) == 0;
    let p = float_text::POW5[k];
    let nh, nl = float_text::mul_wide(m, p);
    // 4x, and the upper and lower bounds.
    let xh = (nh << 2) | (nl >> 62);
    let xl = nl << 2;
    var uh = xh;
    var ul = xl;
    for i in 2 {
        ul += p;
        if ul < p { uh++; }
    }
    var lh = xh;
    var ll = xl;
    for i in (if frac != 0 { 2 } else { 1 }) {
        if ll < p { lh--; }
        ll -= p;
    }
    let low = ((1 as u64) << t) - 1;
    var vr = (xh << (64 - t)) | (xl >> t);
    var vp = (uh << (64 - t)) | (ul >> t);
    var vm = (lh << (64 - t)) | (ll >> t);
    let digits0 = if vr >= 1000000000000000000 { 19 } else { 18 };
    var vr_exact = (xl & low) == 0;
    var vm_exact = even && (ll & low) == 0;
    if !even && (ul & low) == 0 { vp--; }
    var removed = 0;
    var c: u64 = 0;
    if !vr_exact && !vm_exact {
        // Nearly always neither x * 10^k nor an included lower bound is
        // exact, and the digits dropped only round: ryu's common case, two
        // digits a step first, then one.
        var round_up = false;
        let vp100 = vp / 100;
        let vm100 = vm / 100;
        if vp100 > vm100 {
            let vr100 = vr / 100;
            round_up = vr - 100 * vr100 >= 50;
            vr = vr100;
            vp = vp100;
            vm = vm100;
            removed = 2;
        }
        loop {
            let vp10 = vp / 10;
            let vm10 = vm / 10;
            if vp10 <= vm10 { break; }
            let vr10 = vr / 10;
            round_up = vr - 10 * vr10 >= 5;
            vr = vr10;
            vp = vp10;
            vm = vm10;
            removed++;
        }
        c = vr + (if vr == vm || round_up { 1 } else { 0 });
    } else {
        var last: u64 = 0;
        loop {
            let vp10 = vp / 10;
            let vm10 = vm / 10;
            if vp10 <= vm10 { break; }
            let vr10 = vr / 10;
            vm_exact = vm_exact && vm - 10 * vm10 == 0;
            vr_exact = vr_exact && last == 0;
            last = vr - 10 * vr10;
            vr = vr10;
            vp = vp10;
            vm = vm10;
            removed++;
        }
        if vm_exact {
            loop {
                let vm10 = vm / 10;
                if vm - 10 * vm10 != 0 { break; }
                let vr10 = vr / 10;
                vr_exact = vr_exact && last == 0;
                last = vr - 10 * vr10;
                vr = vr10;
                vp /= 10;
                vm = vm10;
                removed++;
            }
        }
        if vr_exact && last == 5 && vr % 2 == 0 { last = 4; }
        c = vr + (if (vr == vm && !vm_exact) || last >= 5 { 1 } else { 0 });
    }
    var len = digits0 - removed;
    if c >= float_text::POW10_U64[len] { len++; }
    put_digits(out[..len], c);
    return len, len + removed - k;
}

// The decimal digits of v, below 10^out.len, zero-padded to fill out: eight
// at a time from the right, and what is left above them two at a time.
inline fn put_digits(out: u8[:], v: u64) {
    var x = v;
    var i = out.len;
    while i >= 8 {
        put8(out, i - 8, x % 100000000);
        x /= 100000000;
        i -= 8;
    }
    while i >= 2 {
        let r = x % 100;
        x /= 100;
        i -= 2;
        out[i] = DIGIT_PAIRS[2 * r];
        out[i + 1] = DIGIT_PAIRS[2 * r + 1];
    }
    if i == 1 { out[0] = ('0' + x) as! u8; }
}

// v, below 10^8, as 8 digits into out[at..at + 8], all at once: four lanes
// of the 64-bit word split their numbers by multiplying by reciprocals until
// each byte holds one digit.
fn put8(out: u8[:], at: i64, v: u64) {
    let merged = (v / 10000) | ((v % 10000) << 32);
    let top = ((merged * 10486) >> 20) & 0x0000007F0000007F;
    let hundreds = ((merged - 100 * top) << 16) + top;
    var tens = ((hundreds * 103) >> 10) & 0x000F000F000F000F;
    tens += (hundreds - 10 * tens) << 8;
    let w = tens | 0x3030303030303030;
    let o = out[at..at + 8];
    for j in 8 { o[j] = (w >> (8 * j)) as! u8; }
}

// --- scanning -------------------------------------------------------------------

// JSON's white space, all of it at or below ' ', so that the first compare
// settles nearly every byte.
fn is_space(c: u8) -> bool { c <= ' ' && (c == ' ' || c == '\n' || c == '\r' || c == '\t') }

// The first position at or after pos that is not white space.
fn skip_space(text: u8[:], pos: i64) -> i64 {
    var p = pos;
    while p < text.len && is_space(text[p]) { p++; }
    return p;
}

// The string whose opening quote is at text[at - 1], from its first byte:
// the position of its closing quote, and whether it holds an escape. -1 if
// it is unterminated or holds a raw control character. Escapes are passed
// over unchecked: decode_string or valid_escapes checks them.
fn scan_string(text: u8[:], at: i64) -> i64, bool {
    guard at >= 0 else { return -1, false; }
    var pos = at;
    var escaped = false;
    while pos < text.len {
        let c = text[pos];
        if c == '"' { return pos, escaped; }
        if c == '\\' { escaped = true; pos += 2; continue; }
        if c < 0x20 { return -1, false; }
        pos++;
    }
    return -1, false;
}

// Whether every escape in text[from..to], the body of a string, is one of
// \" \\ \/ \b \f \n \r \t \uXXXX.
fn valid_escapes(text: u8[:], from: i64, to: i64) -> bool {
    var pos = from;
    while pos < to {
        if text[pos] != '\\' { pos++; continue; }
        guard pos + 1 < to else { return false; }
        let e = text[pos + 1];
        if e == 'u' {
            guard pos + 6 <= to else { return false; }
            for i in 4 {
                if ascii::hex_value(text[pos + 2 + i]) < 0 { return false; }
            }
            pos += 6;
        } else if e == '"' || e == '\\' || e == '/' || e == 'b' || e == 'f' || e == 'n' || e == 'r' || e == 't' {
            pos += 2;
        } else {
            return false;
        }
    }
    return true;
}

// The escaped string text[at..end] decoded onto the end of out, and false
// if an escape is malformed.
fn decode_string(text: u8[:], at: i64, end: i64, out: u8[>..]&) -> const u8[:], bool {
    let first = out.len;
    var pos = at;
    while pos < end {
        let c = text[pos];
        pos++;
        if c != '\\' { out.push(c); continue; }
        let e = text[pos];
        pos++;
        if e == '"' || e == '\\' || e == '/' { out.push(e); }
        else if e == 'n' { out.push('\n'); }
        else if e == 't' { out.push('\t'); }
        else if e == 'r' { out.push('\r'); }
        else if e == 'b' { out.push(8); }
        else if e == 'f' { out.push(12); }
        else if e == 'u' {
            guard pos + 4 <= end else { return out[first..], false; }
            var cp = 0;
            for i in 4 {
                let d = ascii::hex_value(text[pos + i]);
                guard d >= 0 else { return out[first..], false; }
                cp = cp * 16 + d;
            }
            pos += 4;
            // A surrogate pair is two escapes that make one code point; a
            // lone half is kept as the three bytes of its own code.
            if cp >= 0xD800 && cp < 0xDC00 && pos + 6 <= end && text[pos] == '\\' && text[pos + 1] == 'u' {
                var lo = 0;
                for i in 4 {
                    let d = ascii::hex_value(text[pos + 2 + i]);
                    guard d >= 0 else { return out[first..], false; }
                    lo = lo * 16 + d;
                }
                if lo >= 0xDC00 && lo < 0xE000 {
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    pos += 6;
                }
            }
            push_utf8(out, cp);
        }
        else { return out[first..], false; }
    }
    return out[first..], true;
}

// A JSON number, -?(0|[1-9][0-9]*)(.[0-9]+)?([eE][+-]?[0-9]+)?, and where
// it ends; `is_int` when it has neither a fraction nor an exponent and fits
// an i64.
struct Number { value: f64, int: i64, is_int: bool, end: i64 }

// The number starting at text[at], or one with end == at when there is none.
// A number of at most 19 digits, as nearly every number is, is read here,
// rounded by std's float_text::quick; what that leaves open, and any other
// number, is read by scan_number_general.
fn scan_number(text: u8[:], at: i64) -> Number {
    guard at >= 0 else { return Number { value: 0.0, int: 0, is_int: false, end: at }; }
    var pos = at;
    var neg = false;
    if pos < text.len && text[pos] == '-' { neg = true; pos++; }
    let int_start = pos;
    var mant: u64 = 0;
    while pos < text.len && ascii::is_digit(text[pos]) {
        mant = mant * 10 + (text[pos] - '0');
        pos++;
    }
    let int_end = pos;
    let whole = mant;
    var frac_digits = 0;
    if pos < text.len && text[pos] == '.' {
        pos++;
        let frac_start = pos;
        while pos < text.len && ascii::is_digit(text[pos]) {
            mant = mant * 10 + (text[pos] - '0');
            pos++;
        }
        frac_digits = pos - frac_start;
        guard frac_digits > 0 else { return scan_number_general(text, at); }
    }
    let int_digits = int_end - int_start;
    guard int_digits > 0 && (int_digits == 1 || text[int_start] != '0')
          && int_digits + frac_digits <= 19 else {
        return scan_number_general(text, at);
    }
    var exp10 = -frac_digits;
    var end = pos;
    if pos < text.len && (text[pos] == 'e' || text[pos] == 'E') {
        let e, exp_end = scan_exponent(text, pos + 1);
        guard exp_end > pos + 1 else { return scan_number_general(text, at); }
        exp10 += e;
        end = exp_end;
    }
    var v, ok = float_text::quick(mant, exp10, whole, frac_digits, end == pos);
    guard ok else { return scan_number_general(text, at); }
    if neg { v = -v; }
    let is_int = frac_digits == 0 && end == pos && (mant <= MAX_I64 || (neg && mant == MAX_I64 + 1));
    let i = if neg { (0 - mant) as! i64 } else { mant as! i64 };
    return Number { value: v, int: i, is_int: is_int, end: end };
}

// Any number, correctly rounded by std's float_text::nearest.
fn scan_number_general(text: u8[:], at: i64) -> Number {
    let none = Number { value: 0.0, int: 0, is_int: false, end: at };
    guard at >= 0 else { return none; }
    var pos = at;
    var neg = false;
    if pos < text.len && text[pos] == '-' { neg = true; pos++; }
    let int_start = pos;
    while pos < text.len && ascii::is_digit(text[pos]) { pos++; }
    let int_digits = pos - int_start;
    guard int_digits > 0 && (int_digits == 1 || text[int_start] != '0') else { return none; }
    var frac_digits = 0;
    if pos < text.len && text[pos] == '.' {
        pos++;
        let frac_start = pos;
        while pos < text.len && ascii::is_digit(text[pos]) { pos++; }
        frac_digits = pos - frac_start;
        guard frac_digits > 0 else { return none; }
    }
    var end = pos;
    var exp10 = -frac_digits;
    if pos < text.len && (text[pos] == 'e' || text[pos] == 'E') {
        let e, exp_end = scan_exponent(text, pos + 1);
        guard exp_end > pos + 1 else { return none; }
        exp10 += e;
        end = exp_end;
    }
    let mant, taken, dropped = float_text::significant(text, int_start, pos);
    var v = float_text::nearest(text, int_start, pos, exp10, mant, taken, dropped);
    if neg { v = -v; }
    // An integer when every digit was taken and it fits: at most 2^63 - 1,
    // or 2^63 below zero, whose negation wraps to itself.
    let is_int = frac_digits == 0 && end == pos && dropped == 0
                 && (mant <= MAX_I64 || (neg && mant == MAX_I64 + 1));
    let i = if neg { (0 - mant) as! i64 } else { mant as! i64 };
    return Number { value: v, int: i, is_int: is_int, end: end };
}

let MAX_I64: u64 = 9223372036854775807;

// The exponent that follows the 'e' at text[at - 1], and where it ends;
// end == at when it has no digits.
fn scan_exponent(text: u8[:], at: i64) -> i64, i64 {
    var pos = at;
    var neg = false;
    if pos < text.len && (text[pos] == '-' || text[pos] == '+') {
        neg = text[pos] == '-';
        pos++;
    }
    let start = pos;
    var e = 0;
    while pos < text.len && ascii::is_digit(text[pos]) {
        if e < 100000 { e = e * 10 + (text[pos] - '0'); }
        pos++;
    }
    if pos == start { return 0, at; }
    if neg { e = -e; }
    return e, pos;
}

// --- the document tree ----------------------------------------------------------

// A document is one grow-only pool of fixed-size nodes in text order. A
// node is a link to its next sibling, a link to its first child (null but
// in a container), its key (empty in an array) and its value. Keys and
// strings are views of the text they were parsed from, or of the caller's
// buffer for those that held escapes, so nodes are all one size and nothing
// is copied into them. Links are 4-byte self-relative offsets.
struct Node { next: Node&<u32>?, first: Node&<u32>?, key: const u8[:], val: Value }

enum Value {
    Null,
    Bool { v: bool },
    Int { v: i64 },
    Num { v: f64 },
    Str { s: const u8[:] },
    Arr { count: i64 },
    Obj { count: i64 },
}

// A container the parser is inside of: its node, its last child so far and
// how many it has, and whether it is an object.
struct Open { node: Node?, last: Node?, count: i64, is_obj: bool }

// parse's result for text that stops being JSON at byte pos.
fn parse_error(what: const u8[:], pos: i64) -> Node?, u8[>..] { return null, str("json: ", what, " at byte ", pos); }

// Parses text into doc and returns the root, or null and a message naming
// the byte where the text stops being JSON. Strings with escapes are
// decoded onto `decoded`. The parse is one loop over the values in text
// order, with the innermost container in locals and the ones around it on
// a stack. Each node is linked from its previous sibling, or its parent,
// as it is pushed.
fn parse(text: u8[:], doc: Node[>..]&, decoded: u8[>..]&) -> Node?, u8[>..] {
    var pos = 0;
    var root:   Node? = null;
    var parent: Node? = null;       // the innermost container,
    var last:   Node? = null;       // its last child so far,
    var count = 0;                  // how many it has,
    var is_obj = false;             // and whether it is an object
    var outer: Open[>..<] = [];     // the containers around it, innermost last
    var member = false;             // whether the value at the cursor has a key

    // The string whose opening quote is at pos: a slice of the text, or of
    // `decoded` when it holds escapes.
    fn string() -> const u8[:] {
        let start = pos + 1;
        let end, escaped = scan_string(text, start);
        if end >= 0 {
            pos = end + 1;
            if !escaped { return text[start..end]; }
            let s, ok = decode_string(text, start, end, decoded);
            if ok { return s; }
        }
        return parse_error("bad string", pos) from parse;
    }

    // An object member's key and its colon.
    fn member_key() -> const u8[:] {
        pos = skip_space(text, pos);
        guard pos < text.len && text[pos] == '"' else { return parse_error("expected a key", pos) from parse; }
        let k = string();
        pos = skip_space(text, pos);
        guard pos < text.len && text[pos] == ':' else { return parse_error("expected ':'", pos) from parse; }
        pos++;
        return k;
    }

    fn word(w: u8[:]) {
        guard pos + w.len <= text.len && text[pos..pos + w.len] == w else { return parse_error("expected a value", pos) from parse; }
        pos += w.len;
    }

    // The value at pos, c its first byte; a container's count is filled in
    // when it closes.
    fn value(c: u8) -> Value {
        if c == '{' { return Value.Obj { count: 0 }; }
        if c == '[' { return Value.Arr { count: 0 }; }
        if c == '"' { return Value.Str { s: string() }; }
        if c == 't' { word("true"); return Value.Bool { v: true }; }
        if c == 'f' { word("false"); return Value.Bool { v: false }; }
        if c == 'n' { word("null"); return Value.Null; }
        let n = scan_number(text, pos);
        guard n.end > pos else {
            let what = if c == '-' || ascii::is_digit(c) { "bad number" } else { "expected a value" };
            return parse_error(what, pos) from parse;
        }
        pos = n.end;
        if n.is_int { return Value.Int { v: n.int }; }
        return Value.Num { v: n.value };
    }

    loop {
        let key = if member { member_key() } else { "" };
        pos = skip_space(text, pos);
        guard pos < text.len else { return parse_error("unexpected end of input", pos); }
        let c = text[pos];
        let val = value(c);
        let node .= doc.push(Node { next: null, first: null, key: key, val: val });
        if last { last.next .= node; } else if parent { parent.first .= node; } else { root .= node; }
        last .= node;
        count++;
        if c == '{' || c == '[' {
            outer.push(Open { node: parent, last: last, count: count, is_obj: is_obj });
            parent .= node;
            last .= null;
            count = 0;
            is_obj = c == '{';
            pos = skip_space(text, pos + 1);
            if pos >= text.len || text[pos] != (if is_obj { '}' } else { ']' }) {
                member = is_obj;
                continue;
            }
        } else {
            pos = skip_space(text, pos);
        }
        // Past a value: each close bracket completes the innermost container,
        // and a comma starts the next value.
        var more = false;
        while outer.len > 0 && pos < text.len {
            let d = text[pos];
            if d == ',' { pos++; more = true; break; }
            guard d == (if is_obj { '}' } else { ']' }) else {
                return parse_error(if is_obj { "expected ',' or '}'" } else { "expected ',' or ']'" }, pos);
            }
            pos++;
            if parent { parent.val = if is_obj { Value.Obj { count: count } } else { Value.Arr { count: count } }; }
            let o = outer[outer.len - 1];
            outer.pop();
            parent .= o.node;
            last .= o.last;
            count = o.count;
            is_obj = o.is_obj;
            pos = skip_space(text, pos);
        }
        if more { member = is_obj; continue; }
        guard outer.len == 0 else { return parse_error(if is_obj { "unclosed object" } else { "unclosed array" }, pos); }
        guard pos == text.len else { return parse_error("trailing input", pos); }
        return root, str("");
    }
}

// The first member of object n named key; null if there is none, or if n
// is no object or null itself, so that lookups chain.
fn member(n: Node?, key: u8[:]) -> Node? {
    guard n else { return null; }
    match n.val {
        Obj => {},
        _ => { return null; },
    }
    var c = n.first;
    while c {
        if c.key == key { return c; }
        c .= c.next;
    }
    return null;
}

// F(child) for each element of an array or member of an object, in order.
fn each<F>(n: Node&) {
    var c = n.first;
    while c {
        F(c);
        c .= c.next;
    }
}

// A number's value as an f64; false for anything else.
fn as_f64(n: Node?) -> f64, bool {
    guard n else { return 0.0, false; }
    match n.val {
        Num x => { return x.v, true; },
        Int i => { return i.v, true; },
        _ => { return 0.0, false; },
    }
}

// An integer's value; false for anything else, a number with a fraction or
// an exponent included.
fn as_i64(n: Node?) -> i64, bool {
    guard n else { return 0, false; }
    match n.val {
        Int i => { return i.v, true; },
        _ => { return 0, false; },
    }
}

fn as_bool(n: Node?) -> bool, bool {
    guard n else { return false, false; }
    match n.val {
        Bool b => { return b.v, true; },
        _ => { return false, false; },
    }
}

// A string's text, a view of the parsed text or of `decoded`; false for
// anything else.
fn as_string(n: Node?) -> const u8[:], bool {
    guard n else { return "", false; }
    match n.val {
        Str t => { return t.s, true; },
        _ => { return "", false; },
    }
}

// --- reading into the caller's types --------------------------------------------

// A cursor over JSON text for parsers that map it straight onto their own
// types: `each_member` and `each_element` walk a container and hand each
// member or element to a block, which reads it with `read_number`,
// `read_string` and the rest, or passes it over with `skip`. A read that
// meets malformed text records what it expected and where, and moves the
// cursor to the end of the text, so that every read after it fails too and
// every loop ends: the parser checks once, with `finish`, when it is done.
struct Reader { text: const u8[:], pos: i64 = 0, error: const u8[:] = "", error_at: i64 = 0 }

fn reader(text: const u8[:]) -> Reader { Reader { text: text, .. } }

fn fail(r: Reader&, what: const u8[:]) {
    if r.error.len == 0 {
        r.error = what;
        r.error_at = r.pos;
    }
    r.pos = r.text.len;
}

// Whether the text was read without an error and holds nothing but white
// space after what was read; records "trailing input" if it holds more.
fn finish(r: Reader&) -> bool {
    if r.error.len > 0 { return false; }
    peek(r);
    if r.pos < r.text.len { fail(r, "trailing input"); return false; }
    return true;
}

// The error as a message: "json: <what> at byte <n>".
fn message(r: Reader&) -> u8[>..] { str("json: ", r.error, " at byte ", r.error_at) }

// The next byte that is not white space, not consumed; 0 at the end.
fn peek(r: Reader&) -> u8 {
    r.pos = skip_space(r.text, r.pos);
    return if r.pos < r.text.len { r.text[r.pos] } else { 0 };
}

fn read_number(r: Reader&) -> f64 {
    let at = skip_space(r.text, r.pos);
    let n = scan_number(r.text, at);
    r.pos = at;
    if n.end == at { fail(r, "expected a number"); return 0.0; }
    r.pos = n.end;
    return n.value;
}

// A number with neither a fraction nor an exponent that fits an i64.
fn read_int(r: Reader&) -> i64 {
    let at = skip_space(r.text, r.pos);
    let n = scan_number(r.text, at);
    r.pos = at;
    if n.end == at || !n.is_int { fail(r, "expected an integer"); return 0; }
    r.pos = n.end;
    return n.int;
}

fn read_bool(r: Reader&) -> bool {
    let c = peek(r);
    if c == 't' { word(r, "true"); return r.error.len == 0; }
    if c == 'f' { word(r, "false"); return false; }
    fail(r, "expected true or false");
    return false;
}

// A string without escapes as a slice of the text; one with escapes is
// decoded onto `scratch` and returned as a slice of that.
fn read_string(r: Reader&, scratch: u8[>..]&) -> const u8[:] {
    if peek(r) != '"' { fail(r, "expected a string"); return ""; }
    let start = r.pos + 1;
    let end, escaped = scan_string(r.text, start);
    if end < 0 { fail(r, "bad string"); return ""; }
    r.pos = end + 1;
    if !escaped { return r.text[start..end]; }
    let s, ok = decode_string(r.text, start, end, scratch);
    if !ok {
        r.pos = start - 1;
        fail(r, "bad escape");
    }
    return s;
}

// F(key) for each member of the object at the cursor; F reads the value.
// Keys are handed over as written, so one with escapes in it never equals
// a plain one.
fn each_member<F>(r: Reader&) {
    if peek(r) != '{' { fail(r, "expected '{'"); return; }
    r.pos++;
    if peek(r) == '}' { r.pos++; return; }
    loop {
        if peek(r) != '"' { fail(r, "expected a key"); return; }
        let start = r.pos + 1;
        let end, escaped = scan_string(r.text, start);
        if end < 0 || (escaped && !valid_escapes(r.text, start, end)) { fail(r, "bad string"); return; }
        r.pos = end + 1;
        if peek(r) != ':' { fail(r, "expected ':'"); return; }
        r.pos++;
        F(r.text[start..end]);
        let c = peek(r);
        if c == ',' { r.pos++; continue; }
        if c == '}' { r.pos++; } else { fail(r, "expected ',' or '}'"); }
        return;
    }
}

// F() for each element of the array at the cursor; F reads the element.
fn each_element<F>(r: Reader&) {
    if peek(r) != '[' { fail(r, "expected '['"); return; }
    r.pos++;
    if peek(r) == ']' { r.pos++; return; }
    loop {
        F();
        let c = peek(r);
        if c == ',' { r.pos++; continue; }
        if c == ']' { r.pos++; } else { fail(r, "expected ',' or ']'"); }
        return;
    }
}

fn word(r: Reader&, w: u8[:]) {
    if r.pos + w.len <= r.text.len && r.text[r.pos..r.pos + w.len] == w { r.pos += w.len; }
    else { fail(r, "expected a value"); }
}

// Passes over the value at the cursor, checking that it is well formed.
// A string, the value most often passed over, is scanned here; anything
// else goes through skip_value's loop.
fn skip(r: Reader&) {
    if peek(r) != '"' { skip_value(r); return; }
    let end, escaped = scan_string(r.text, r.pos + 1);
    if end < 0 || (escaped && !valid_escapes(r.text, r.pos + 1, end)) { fail(r, "bad string"); return; }
    r.pos = end + 1;
}

// skip for any value: one loop over the values in it, with the containers
// around the cursor on a stack.
fn skip_value(r: Reader&) {
    var open: bool[>..<] = [];      // the containers around the cursor, true for an object
    var member = false;             // whether the value at the cursor has a key
    loop {
        if member {
            if peek(r) != '"' { fail(r, "expected a key"); return; }
            let end, escaped = scan_string(r.text, r.pos + 1);
            if end < 0 || (escaped && !valid_escapes(r.text, r.pos + 1, end)) { fail(r, "bad string"); return; }
            r.pos = end + 1;
            if peek(r) != ':' { fail(r, "expected ':'"); return; }
            r.pos++;
        }
        let c = peek(r);
        if c == '{' || c == '[' {
            r.pos++;
            open.push(c == '{');
            if peek(r) != (if c == '{' { '}' } else { ']' }) {
                member = c == '{';
                continue;
            }
            r.pos++;
            open.pop();
        } else if c == '"' {
            let end, escaped = scan_string(r.text, r.pos + 1);
            if end < 0 || (escaped && !valid_escapes(r.text, r.pos + 1, end)) { fail(r, "bad string"); return; }
            r.pos = end + 1;
        } else if c == 't' {
            word(r, "true");
        } else if c == 'f' {
            word(r, "false");
        } else if c == 'n' {
            word(r, "null");
        } else if c == '-' || ascii::is_digit(c) {
            read_number(r);
        } else {
            fail(r, "expected a value");
            return;
        }
        // Past a value: each close bracket ends the innermost container,
        // and a comma starts the next value.
        member = false;
        loop {
            if open.len == 0 { return; }
            let in_obj = open[open.len - 1];
            let d = peek(r);
            if d == ',' {
                r.pos++;
                member = in_obj;
                break;
            }
            if d != (if in_obj { '}' } else { ']' }) {
                fail(r, if in_obj { "expected ',' or '}'" } else { "expected ',' or ']'" });
                return;
            }
            r.pos++;
            open.pop();
        }
    }
}
)GOOSE6";
static constexpr char stdlib_7[]=R"GOOSE7(// The Goose standard library: `mat` (docs/stdlib.md): square matrices for
// 2D and 3D transforms, over vec's vectors. A matrix is a fixed array of
// its columns, as GLSL's are: m[i] is column i, m[i].y the element in row 1
// of it, and a float4x4 is laid out as a uniform block lays out GLSL's
// mat4. Elementwise + - and scalar * / are the language's (§6.1), which is
// also what a * b of two matrices is (GLSL's matrixCompMult): the products
// are mul(). The names are GLSL's, and glm's where GLSL has none
// (projections). Float types only. A call whose arguments are all literals
// works in f64, as math's functions do; one typed f32 argument makes it f32.

import math;
import vec;

type float2x2 = float2[2];
type float3x3 = float3[3];
type float4x4 = float4[4];
type double2x2 = double2[2];
type double3x3 = double3[3];
type double4x4 = double4[4];

let float2x2_identity: float2x2 = [float2 { 1.0, 0.0 }, float2 { 0.0, 1.0 }];
let float3x3_identity: float3x3 = [float3 { 1.0, 0.0, 0.0 }, float3 { 0.0, 1.0, 0.0 },
                                   float3 { 0.0, 0.0, 1.0 }];
let float4x4_identity: float4x4 = [float4 { 1.0, 0.0, 0.0, 0.0 }, float4 { 0.0, 1.0, 0.0, 0.0 },
                                   float4 { 0.0, 0.0, 1.0, 0.0 }, float4 { 0.0, 0.0, 0.0, 1.0 }];
let double2x2_identity: double2x2 = [double2 { 1.0, 0.0 }, double2 { 0.0, 1.0 }];
let double3x3_identity: double3x3 = [double3 { 1.0, 0.0, 0.0 }, double3 { 0.0, 1.0, 0.0 },
                                     double3 { 0.0, 0.0, 1.0 }];
let double4x4_identity: double4x4 = [double4 { 1.0, 0.0, 0.0, 0.0 }, double4 { 0.0, 1.0, 0.0, 0.0 },
                                     double4 { 0.0, 0.0, 1.0, 0.0 }, double4 { 0.0, 0.0, 0.0, 1.0 }];

// --- products ---------------------------------------------------------------

// mul(m, v) is GLSL's m * v, the column vector v transformed by m.
fn mul<T>(m: vec2<T>[2], v: vec2<T>) -> vec2<T> { m[0] * v.x + m[1] * v.y }
fn mul<T>(m: vec3<T>[3], v: vec3<T>) -> vec3<T> { m[0] * v.x + m[1] * v.y + m[2] * v.z }
fn mul<T>(m: vec4<T>[4], v: vec4<T>) -> vec4<T> {
    m[0] * v.x + m[1] * v.y + m[2] * v.z + m[3] * v.w
}

// mul(v, m) is GLSL's v * m, the row vector v times m: mul(transpose(m), v).
fn mul<T>(v: vec2<T>, m: vec2<T>[2]) -> vec2<T> { vec2<T> { dot(v, m[0]), dot(v, m[1]) } }
fn mul<T>(v: vec3<T>, m: vec3<T>[3]) -> vec3<T> {
    vec3<T> { dot(v, m[0]), dot(v, m[1]), dot(v, m[2]) }
}
fn mul<T>(v: vec4<T>, m: vec4<T>[4]) -> vec4<T> {
    vec4<T> { dot(v, m[0]), dot(v, m[1]), dot(v, m[2]), dot(v, m[3]) }
}

// mul(a, b) is GLSL's a * b: b's transform, then a's.
fn mul<T>(a: vec2<T>[2], b: vec2<T>[2]) -> vec2<T>[2] { [mul(a, b[0]), mul(a, b[1])] }
fn mul<T>(a: vec3<T>[3], b: vec3<T>[3]) -> vec3<T>[3] {
    [mul(a, b[0]), mul(a, b[1]), mul(a, b[2])]
}
fn mul<T>(a: vec4<T>[4], b: vec4<T>[4]) -> vec4<T>[4] {
    [mul(a, b[0]), mul(a, b[1]), mul(a, b[2]), mul(a, b[3])]
}

// GLSL's outerProduct: c times r transposed, so column j is c * r's j-th.
fn outer_product<T>(c: vec2<T>, r: vec2<T>) -> vec2<T>[2] { [c * r.x, c * r.y] }
fn outer_product<T>(c: vec3<T>, r: vec3<T>) -> vec3<T>[3] { [c * r.x, c * r.y, c * r.z] }
fn outer_product<T>(c: vec4<T>, r: vec4<T>) -> vec4<T>[4] {
    [c * r.x, c * r.y, c * r.z, c * r.w]
}

// --- rows, transposes, inverses -----------------------------------------------

fn transpose<T>(m: vec2<T>[2]) -> vec2<T>[2] {
    [vec2<T> { m[0].x, m[1].x }, vec2<T> { m[0].y, m[1].y }]
}
fn transpose<T>(m: vec3<T>[3]) -> vec3<T>[3] {
    [vec3<T> { m[0].x, m[1].x, m[2].x }, vec3<T> { m[0].y, m[1].y, m[2].y },
     vec3<T> { m[0].z, m[1].z, m[2].z }]
}
fn transpose<T>(m: vec4<T>[4]) -> vec4<T>[4] {
    [vec4<T> { m[0].x, m[1].x, m[2].x, m[3].x }, vec4<T> { m[0].y, m[1].y, m[2].y, m[3].y },
     vec4<T> { m[0].z, m[1].z, m[2].z, m[3].z }, vec4<T> { m[0].w, m[1].w, m[2].w, m[3].w }]
}

// Row i of m; a column is m[i]. Bounds-checked, as m[i] is.
fn row<T>(m: vec2<T>[2], i: i64) -> vec2<T> { transpose(m)[i] }
fn row<T>(m: vec3<T>[3], i: i64) -> vec3<T> { transpose(m)[i] }
fn row<T>(m: vec4<T>[4], i: i64) -> vec4<T> { transpose(m)[i] }

fn determinant<T>(m: vec2<T>[2]) -> T { m[0].x * m[1].y - m[1].x * m[0].y }
fn determinant<T>(m: vec3<T>[3]) -> T { dot(m[0], cross(m[1], m[2])) }
fn determinant<T>(m: vec4<T>[4]) -> T {
    let a = xyz(m[0]);
    let b = xyz(m[1]);
    let c = xyz(m[2]);
    let d = xyz(m[3]);
    dot(cross(a, b), c * m[3].w - d * m[2].w) + dot(cross(c, d), a * m[1].w - b * m[0].w)
}

// The inverse from the cofactors; a singular matrix gives infinities and
// NaNs, where GLSL leaves the result undefined.
fn inverse<T>(m: vec2<T>[2]) -> vec2<T>[2] {
    let r = 1.0 / determinant(m);
    [vec2<T> { m[1].y * r, -m[0].y * r }, vec2<T> { -m[1].x * r, m[0].x * r }]
}
fn inverse<T>(m: vec3<T>[3]) -> vec3<T>[3] {
    // The rows of the inverse are the columns' pairwise cross products.
    let r0 = cross(m[1], m[2]);
    let r1 = cross(m[2], m[0]);
    let r2 = cross(m[0], m[1]);
    let r = 1.0 / dot(r2, m[2]);
    transpose([r0 * r, r1 * r, r2 * r])
}
fn inverse<T>(m: vec4<T>[4]) -> vec4<T>[4] {
    // Lengyel's form (Foundations of Game Engine Development, vol. 1):
    // the columns' upper three components a b c d and bottom row x y z w.
    let a = xyz(m[0]);
    let b = xyz(m[1]);
    let c = xyz(m[2]);
    let d = xyz(m[3]);
    let x = m[0].w;
    let y = m[1].w;
    let z = m[2].w;
    let w = m[3].w;
    var s = cross(a, b);
    var t = cross(c, d);
    var u = a * y - b * x;
    var v = c * w - d * z;
    let r = 1.0 / (dot(s, v) + dot(t, u));
    s *= r;
    t *= r;
    u *= r;
    v *= r;
    let r0 = cross(b, v) + t * y;
    let r1 = cross(v, a) - t * x;
    let r2 = cross(d, u) + s * w;
    let r3 = cross(u, c) - s * z;
    transpose([vec4<T> { r0.x, r0.y, r0.z, -dot(b, t) }, vec4<T> { r1.x, r1.y, r1.z, dot(a, t) },
               vec4<T> { r2.x, r2.y, r2.z, -dot(d, s) }, vec4<T> { r3.x, r3.y, r3.z, dot(c, s) }])
}

// --- size conversions -----------------------------------------------------------

// GLSL's mat3(m4) and mat2(m3): the upper-left part.
fn to3x3<T>(m: vec4<T>[4]) -> vec3<T>[3] { [xyz(m[0]), xyz(m[1]), xyz(m[2])] }
fn to2x2<T>(m: vec3<T>[3]) -> vec2<T>[2] { [xy(m[0]), xy(m[1])] }

// GLSL's mat4(m3) and mat3(m2): m in the upper left, the identity elsewhere.
fn to4x4<T>(m: vec3<T>[3]) -> vec4<T>[4] {
    [vec4<T> { m[0].x, m[0].y, m[0].z, 0.0 }, vec4<T> { m[1].x, m[1].y, m[1].z, 0.0 },
     vec4<T> { m[2].x, m[2].y, m[2].z, 0.0 }, vec4<T> { 0.0, 0.0, 0.0, 1.0 }]
}
fn to3x3<T>(m: vec2<T>[2]) -> vec3<T>[3] {
    [vec3<T> { m[0].x, m[0].y, 0.0 }, vec3<T> { m[1].x, m[1].y, 0.0 }, vec3<T> { 0.0, 0.0, 1.0 }]
}

// --- 3D transforms ------------------------------------------------------------------

// These build a transform, as gfx's do, where glm's translate(m, v) and
// friends multiply one into m: glm's translate(m, t) is mul(m, translate(t)).
fn translate<T>(t: vec3<T>) -> vec4<T>[4] {
    [vec4<T> { 1.0, 0.0, 0.0, 0.0 }, vec4<T> { 0.0, 1.0, 0.0, 0.0 }, vec4<T> { 0.0, 0.0, 1.0, 0.0 },
     vec4<T> { t.x, t.y, t.z, 1.0 }]
}

fn scale<T>(s: vec3<T>) -> vec4<T>[4] {
    [vec4<T> { s.x, 0.0, 0.0, 0.0 }, vec4<T> { 0.0, s.y, 0.0, 0.0 }, vec4<T> { 0.0, 0.0, s.z, 0.0 },
     vec4<T> { 0.0, 0.0, 0.0, 1.0 }]
}

// A rotation of `angle` radians about `axis`, counterclockwise looking down
// the axis toward the origin. The axis need not be unit length.
fn rotate<T>(axis: vec3<T>, angle: T) -> vec4<T>[4] {
    let a = normalize(axis);
    let c = cos(angle);
    let s = sin(angle);
    let k = 1.0 - c;
    [vec4<T> { c + a.x * a.x * k, a.y * a.x * k + a.z * s, a.z * a.x * k - a.y * s, 0.0 },
     vec4<T> { a.x * a.y * k - a.z * s, c + a.y * a.y * k, a.z * a.y * k + a.x * s, 0.0 },
     vec4<T> { a.x * a.z * k + a.y * s, a.y * a.z * k - a.x * s, c + a.z * a.z * k, 0.0 },
     vec4<T> { 0.0, 0.0, 0.0, 1.0 }]
}

fn rotate_x<T>(angle: T) -> vec4<T>[4] {
    let c = cos(angle);
    let s = sin(angle);
    [vec4<T> { 1.0, 0.0, 0.0, 0.0 }, vec4<T> { 0.0, c, s, 0.0 }, vec4<T> { 0.0, -s, c, 0.0 },
     vec4<T> { 0.0, 0.0, 0.0, 1.0 }]
}
fn rotate_y<T>(angle: T) -> vec4<T>[4] {
    let c = cos(angle);
    let s = sin(angle);
    [vec4<T> { c, 0.0, -s, 0.0 }, vec4<T> { 0.0, 1.0, 0.0, 0.0 }, vec4<T> { s, 0.0, c, 0.0 },
     vec4<T> { 0.0, 0.0, 0.0, 1.0 }]
}
fn rotate_z<T>(angle: T) -> vec4<T>[4] {
    let c = cos(angle);
    let s = sin(angle);
    [vec4<T> { c, s, 0.0, 0.0 }, vec4<T> { -s, c, 0.0, 0.0 }, vec4<T> { 0.0, 0.0, 1.0, 0.0 },
     vec4<T> { 0.0, 0.0, 0.0, 1.0 }]
}

// The point p (w = 1) transformed by m, divided by the result's w, so a
// projection's point comes out in normalized device coordinates.
fn transform_point<T>(m: vec4<T>[4], p: vec3<T>) -> vec3<T> {
    let r = m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3];
    xyz(r) / r.w
}

// The direction v (w = 0) transformed by m: no translation.
fn transform_vector<T>(m: vec4<T>[4], v: vec3<T>) -> vec3<T> {
    xyz(m[0] * v.x + m[1] * v.y + m[2] * v.z)
}

// --- cameras ------------------------------------------------------------------------

// Right-handed, looking down -z, into SDL_GPU's clip space (gfx's, on every
// backend): y up, depth 0 at `near` and 1 at `far`. As gfx's functions of
// the same names, and glm's perspectiveRH_ZO, orthoRH_ZO and lookAtRH.
fn perspective<T>(fovy: T, aspect: T, near: T, far: T) -> vec4<T>[4] {
    let f = 1.0 / tan(fovy * 0.5);
    [vec4<T> { f / aspect, 0.0, 0.0, 0.0 }, vec4<T> { 0.0, f, 0.0, 0.0 },
     vec4<T> { 0.0, 0.0, far / (near - far), -1.0 }, vec4<T> { 0.0, 0.0, near * far / (near - far), 0.0 }]
}

fn ortho<T>(left: T, right: T, bottom: T, top: T, near: T, far: T) -> vec4<T>[4] {
    [vec4<T> { 2.0 / (right - left), 0.0, 0.0, 0.0 }, vec4<T> { 0.0, 2.0 / (top - bottom), 0.0, 0.0 },
     vec4<T> { 0.0, 0.0, 1.0 / (near - far), 0.0 },
     vec4<T> { (left + right) / (left - right), (top + bottom) / (bottom - top), near / (near - far), 1.0 }]
}

// For 2D: the ortho above with near -1 and far 1, so z = 0 is at depth 0.5
// and either side of it is in view. glm's four-argument ortho is for GL's
// depth range instead, and sends a positive z behind the near plane.
fn ortho<T>(left: T, right: T, bottom: T, top: T) -> vec4<T>[4] {
    ortho(left, right, bottom, top, -1.0, 1.0)
}

// The view from `eye` toward `target`, with `up` toward the top of the view.
// NaN where `up` is parallel to the direction of view.
fn look_at<T>(eye: vec3<T>, target: vec3<T>, up: vec3<T>) -> vec4<T>[4] {
    let f = normalize(target - eye);
    let s = normalize(cross(f, up));
    let u = cross(s, f);
    [vec4<T> { s.x, u.x, -f.x, 0.0 }, vec4<T> { s.y, u.y, -f.y, 0.0 }, vec4<T> { s.z, u.z, -f.z, 0.0 },
     vec4<T> { -dot(s, eye), -dot(u, eye), dot(f, eye), 1.0 }]
}

// --- 2D transforms ------------------------------------------------------------------

// Homogeneous 3x3 transforms of 2D points, with the translation in m[2].
fn translate<T>(t: vec2<T>) -> vec3<T>[3] {
    [vec3<T> { 1.0, 0.0, 0.0 }, vec3<T> { 0.0, 1.0, 0.0 }, vec3<T> { t.x, t.y, 1.0 }]
}

fn scale<T>(s: vec2<T>) -> vec3<T>[3] {
    [vec3<T> { s.x, 0.0, 0.0 }, vec3<T> { 0.0, s.y, 0.0 }, vec3<T> { 0.0, 0.0, 1.0 }]
}

// Counterclockwise by `angle` radians, with x right and y up.
fn rotate<T>(angle: T) -> vec3<T>[3] {
    let c = cos(angle);
    let s = sin(angle);
    [vec3<T> { c, s, 0.0 }, vec3<T> { -s, c, 0.0 }, vec3<T> { 0.0, 0.0, 1.0 }]
}

fn transform_point<T>(m: vec3<T>[3], p: vec2<T>) -> vec2<T> {
    let r = m[0] * p.x + m[1] * p.y + m[2];
    xy(r) / r.z
}

fn transform_vector<T>(m: vec3<T>[3], v: vec2<T>) -> vec2<T> { xy(m[0] * v.x + m[1] * v.y) }
)GOOSE7";
static constexpr char stdlib_8[]=R"GOOSE8(// The Goose standard library: `math` (docs/stdlib.md): libm, declared once
// per function and float width (spec §7.10), plus the constants and
// conversions that need no C. floor/ceil/round/trunc return floats, as in C;
// `as i64` converts. Float `%` is already fmod (§6.1). sqrt is the runtime's
// (runtime_ext.h), which has no errno to set and so compiles to the bare
// square root instruction where the C compiler allows. The functions C has
// set errno are libm's under the runtime's names, which tell the C compiler
// they depend on their arguments alone (Goose has no errno).

extern fn sqrt(x: f64) -> f64 = "gs_sqrt";            extern fn sqrt(x: f32) -> f32 = "gs_sqrtf";
extern fn sin(x: f64) -> f64 = "gs_sin";              extern fn sin(x: f32) -> f32 = "gs_sinf";
extern fn cos(x: f64) -> f64 = "gs_cos";              extern fn cos(x: f32) -> f32 = "gs_cosf";
extern fn tan(x: f64) -> f64 = "gs_tan";              extern fn tan(x: f32) -> f32 = "gs_tanf";
extern fn asin(x: f64) -> f64 = "gs_asin";            extern fn asin(x: f32) -> f32 = "gs_asinf";
extern fn acos(x: f64) -> f64 = "gs_acos";            extern fn acos(x: f32) -> f32 = "gs_acosf";
extern fn atan(x: f64) -> f64 = "gs_atan";            extern fn atan(x: f32) -> f32 = "gs_atanf";
extern fn atan2(y: f64, x: f64) -> f64 = "gs_atan2";  extern fn atan2(y: f32, x: f32) -> f32 = "gs_atan2f";
extern fn exp(x: f64) -> f64 = "gs_exp";              extern fn exp(x: f32) -> f32 = "gs_expf";
extern fn log(x: f64) -> f64 = "gs_log";              extern fn log(x: f32) -> f32 = "gs_logf";
extern fn log2(x: f64) -> f64 = "gs_log2";            extern fn log2(x: f32) -> f32 = "gs_log2f";
extern fn log10(x: f64) -> f64 = "gs_log10";          extern fn log10(x: f32) -> f32 = "gs_log10f";
extern fn pow(x: f64, y: f64) -> f64 = "gs_pow";      extern fn pow(x: f32, y: f32) -> f32 = "gs_powf";
extern fn hypot(x: f64, y: f64) -> f64 = "gs_hypot";  extern fn hypot(x: f32, y: f32) -> f32 = "gs_hypotf";
extern fn cbrt(x: f64) -> f64 = "gs_cbrt";            extern fn cbrt(x: f32) -> f32 = "gs_cbrtf";
extern fn exp2(x: f64) -> f64 = "gs_exp2";            extern fn exp2(x: f32) -> f32 = "gs_exp2f";
extern fn expm1(x: f64) -> f64 = "gs_expm1";          extern fn expm1(x: f32) -> f32 = "gs_expm1f";
extern fn log1p(x: f64) -> f64 = "gs_log1p";          extern fn log1p(x: f32) -> f32 = "gs_log1pf";
extern fn sinh(x: f64) -> f64 = "gs_sinh";            extern fn sinh(x: f32) -> f32 = "gs_sinhf";
extern fn cosh(x: f64) -> f64 = "gs_cosh";            extern fn cosh(x: f32) -> f32 = "gs_coshf";
extern fn tanh(x: f64) -> f64 = "gs_tanh";            extern fn tanh(x: f32) -> f32 = "gs_tanhf";
// x * y + z, rounded once where the code is built for FMA and twice where it
// is not: which is the implementation's, so results may differ between
// machines (§7.12). A simd fn's versions past the baseline round once.
extern fn mul_add(x: f64, y: f64, z: f64) -> f64 = "gs_mul_add";
extern fn mul_add(x: f32, y: f32, z: f32) -> f32 = "gs_mul_addf";
extern fn floor(x: f64) -> f64;                       extern fn floor(x: f32) -> f32 = "floorf";
extern fn ceil(x: f64) -> f64;                        extern fn ceil(x: f32) -> f32 = "ceilf";
extern fn round(x: f64) -> f64;                       extern fn round(x: f32) -> f32 = "roundf";
extern fn trunc(x: f64) -> f64;                       extern fn trunc(x: f32) -> f32 = "truncf";
// x's magnitude with y's sign, -0.0 and NaN's sign included: the sign bit,
// which no comparison can read.
extern fn copysign(x: f64, y: f64) -> f64;            extern fn copysign(x: f32, y: f32) -> f32 = "copysignf";

let PI = 3.141592653589793;
let TAU = 6.283185307179586;
let E = 2.718281828459045;
let INF = 1.0 / 0.0;
let NAN = 0.0 / 0.0;

// Both widths, as libm's functions above. The f32 forms multiply by the
// ratio written out, which rounds to f32 once; 180.0 / PI worked out in
// f32 rounds PI first and comes out an ulp off.
fn radians(deg: f64) -> f64 { deg * (PI / 180.0) }
fn radians(deg: f32) -> f32 { deg * 0.017453292519943295 }
fn degrees(rad: f64) -> f64 { rad * (180.0 / PI) }
fn degrees(rad: f32) -> f32 { rad * 57.29577951308232 }

// x - x is 0 for every finite x, and NaN for an infinity or a NaN.
fn is_nan(x: f64) -> bool { x != x }
fn is_nan(x: f32) -> bool { x != x }
fn is_inf(x: f64) -> bool { x == x && (x - x) != (x - x) }
fn is_inf(x: f32) -> bool { x == x && (x - x) != (x - x) }
fn is_finite(x: f64) -> bool { x - x == 0.0 }
fn is_finite(x: f32) -> bool { x - x == 0.0 }

// x - floor(x), as GLSL's fract: in [0, 1) for a negative x as well
// (fract(-0.25) is 0.75), though a tiny negative x rounds up to 1.0. NaN
// for an infinity or a NaN.
fn fract(x: f64) -> f64 { x - floor(x) }
fn fract(x: f32) -> f32 { x - floor(x) }

// The fraction of the way from a to b that v is, the inverse of std's lerp:
// 0 at a, 1 at b, and past them outside [a, b]. Not clamped; NaN or an
// infinity when a == b, or when b - a or v - a overflows.
fn inverse_lerp(a: f64, b: f64, v: f64) -> f64 { (v - a) / (b - a) }
fn inverse_lerp(a: f32, b: f32, v: f32) -> f32 { (v - a) / (b - a) }

// GLSL's smoothstep: 0 at or below edge0, 1 at or above edge1, and the
// cubic 3t^2 - 2t^3 of t = inverse_lerp(edge0, edge1, x) between. edge0 >
// edge1 runs it backwards; edge0 == edge1, which GLSL leaves undefined, is
// 0 below the edge, 1 above it and NaN at it.
fn smoothstep(edge0: f64, edge1: f64, x: f64) -> f64 {
    var t = (x - edge0) / (edge1 - edge0);
    if t < 0.0 { t = 0.0; } else if t > 1.0 { t = 1.0; }
    t * t * (3.0 - 2.0 * t)
}
fn smoothstep(edge0: f32, edge1: f32, x: f32) -> f32 {
    var t = (x - edge0) / (edge1 - edge0);
    if t < 0.0 { t = 0.0; } else if t > 1.0 { t = 1.0; }
    t * t * (3.0 - 2.0 * t)
}

// An angle in radians brought into [-PI, PI) by whole turns: PI itself
// wraps to -PI, as a floored remainder would. A huge input's quotient can
// round and leave the remainder many turns out, so repeat the reduction
// until it lands in range; for such inputs only the range is promised.
// NaN for an infinity or a NaN.
fn wrap_angle(x: f64) -> f64 {
    var r = x - TAU * floor((x + PI) / TAU);
    while r >= PI || r < -PI { r -= TAU * floor((r + PI) / TAU); }
    r
}
fn wrap_angle(x: f32) -> f32 {
    var r = x - TAU * floor((x + PI) / TAU);
    while r >= PI || r < -PI { r -= TAU * floor((r + PI) / TAU); }
    r
}
)GOOSE8";
static constexpr char stdlib_9[]=R"GOOSE9(// The Goose standard library: `os` (docs/stdlib.md): a thin layer over the
// C in src/runtime/runtime_os.h (spec §7.10) -- enough to write tools and
// benchmarks. Text goes into builders the caller passes (§2.2 of the
// design); two-outcome calls return a trailing bool.

import std;

// Return unused complete pages of this thread program's data stacks to the
// OS. Live values, limited-array capacity and virtual reservations remain;
// future growth still works. Call after a large workload, not for every
// temporary. False means an OS request failed.
extern fn trim_memory() -> bool = "gs_trim_memory";

// Files. Paths are UTF-8 everywhere, Windows included.
extern fn read_file(path: const u8[:], out: u8[>..]&) -> bool = "gs_os_read_file";    // appends the whole file
// Appends up to max bytes starting at a byte offset. Returns -1 on error.
extern fn read_file(path: const u8[:], offset: i64, max: i64, out: u8[>..]&) -> i64 = "gs_os_read_file_range";
extern fn write_file(path: const u8[:], data: const u8[:]) -> bool = "gs_os_write_file";
// All or nothing: a new file beside `path`, flushed to disk and renamed over it.
extern fn write_file_atomic(path: const u8[:], data: const u8[:]) -> bool = "gs_os_write_file_atomic";
extern fn append_file(path: const u8[:], data: const u8[:]) -> bool = "gs_os_append_file";
extern fn file_exists(path: const u8[:]) -> bool = "gs_os_file_exists";    // a file, not a directory
extern fn delete_file(path: const u8[:]) -> bool = "gs_os_remove_file";
// Replaces `to`, if there is one, in a single step.
extern fn rename_file(from: const u8[:], to: const u8[:]) -> bool = "gs_os_rename_file";

// Directories.
extern fn make_dir(path: const u8[:]) -> bool = "gs_os_make_dir";         // true if one is there afterwards
extern fn is_dir(path: const u8[:]) -> bool = "gs_os_is_dir";
extern fn delete_dir(path: const u8[:]) -> bool = "gs_os_remove_dir";     // an empty one
// Appends each entry's name and a '\n', sorted bytewise, "." and ".." left out.
extern fn list_dir(path: const u8[:], out: u8[>..]&) -> bool = "gs_os_list_dir";

// Standard streams.
extern fn read_line(out: u8[>..]&) -> bool = "gs_os_read_line";  // one line of stdin, no newline; false at end
extern fn read_stdin(out: u8[>..]&) = "gs_os_read_stdin";        // everything until end of input
extern fn read_stdin(out: u8[>..]&, max: i64) -> bool = "gs_os_read_stdin_max";  // up to max bytes; false at end
extern fn write_stdout(s: const u8[:]) = "gs_os_write_stdout";
extern fn write_stderr(s: const u8[:]) = "gs_os_write_stderr";
extern fn flush_stdout() = "gs_os_flush_stdout";

// Arguments and environment.
extern fn arg_count() -> i64 = "gs_os_arg_count";
extern fn arg(i: i64, out: u8[>..]&) = "gs_os_arg";            // appends argument i (0 = the program)
extern fn env(name: const u8[:], out: u8[>..]&) -> bool = "gs_os_getenv";

// Application resources: the entry source's directory in JIT, the executable's
// directory in AOT (Contents/Resources/ in a macOS .app). Absolute UTF-8 with
// a trailing separator, ready to concatenate. Ordinary file paths still use cwd.
// The builder form appends nothing on failure; the string form aborts on failure.
extern fn resource_dir(out: u8[>..]&) -> bool = "gs_os_resource_dir";
fn resource_dir() -> u8[>..] {
    var out: u8[>..] = [];
    if !resource_dir(out) { abort("cannot locate the application resource directory"); }
    return out;
}

// The bytes behind args(): grow-only, so the slices handed out stay valid
// however many times it is called.
var argv_text: u8[>..] = [];

fn args() -> u8[:][>..] {
    var out: u8[:][>..] = [];
    for i in arg_count() {
        let start = argv_text.len;
        arg(i, argv_text);
        out.push(argv_text[start..]);
    }
    return out;
}

// Time.
extern fn time_ns() -> i64 = "gs_os_time_ns";    // wall clock, nanoseconds since the epoch
extern fn clock_ns() -> i64 = "gs_os_clock_ns";  // monotonic, high resolution
extern fn sleep_ms(ms: i64) = "gs_os_sleep_ms";

// A nanosecond count past 2^53 rounds to the nearest f64. A sleep is whole
// milliseconds, truncated: `as!`, since that drops the fraction on purpose.
fn time() -> f64 { time_ns() / 1000000000.0 }
fn clock() -> f64 { clock_ns() / 1000000000.0 }
fn sleep(seconds: f64) { sleep_ms((seconds * 1000.0) as! i64) }

// Entropy, for seeding an rng.
extern fn random_seed() -> u64 = "gs_os_random_u64";

// Fills out with cryptographically secure random bytes from the OS, for
// keys and nonces: getentropy(3), or ProcessPrng on Windows. False if the OS
// gives none, and then out is not to be used.
extern fn random_bytes(out: u8[:]) -> bool = "gs_os_random_bytes";
)GOOSE9";
static constexpr char stdlib_10[]=R"GOOSE10(// The Goose standard library: `quat` (docs/stdlib.md): quaternions for 3D
// rotations, with glm's names, and their conversions to and from mat's
// matrices. Elementwise + - and scalar * / are the language's (§6.1),
// which is also what a * b of two quaternions is: the product is mul().
// Float types only, and as in mat, a call whose arguments are all literals
// works in f64.

import math;
import vec;
import mat;

// x, y, z the vector part and w the scalar part, in glm's storage order. A
// rotation is a unit quaternion.
struct quat<T> { x: T, y: T, z: T, w: T }

type floatq = quat<f32>;
type doubleq = quat<f64>;

let floatq_identity = floatq { 0.0, 0.0, 0.0, 1.0 };
let doubleq_identity = doubleq { 0.0, 0.0, 0.0, 1.0 };

fn dot<T>(a: quat<T>, b: quat<T>) -> T { a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w }
fn length_sq<T>(q: quat<T>) -> T { dot(q, q) }
fn length<T>(q: quat<T>) -> T { sqrt(dot(q, q)) }
fn normalize<T>(q: quat<T>) -> quat<T> { q / length(q) }
fn conjugate<T>(q: quat<T>) -> quat<T> { quat<T> { -q.x, -q.y, -q.z, q.w } }
// conjugate(q) for a unit quaternion.
fn inverse<T>(q: quat<T>) -> quat<T> { conjugate(q) / dot(q, q) }

// The Hamilton product, glm's a * b: b's rotation, then a's.
fn mul<T>(a: quat<T>, b: quat<T>) -> quat<T> {
    quat<T> { a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y + a.y * b.w + a.z * b.x - a.x * b.z,
              a.w * b.z + a.z * b.w + a.x * b.y - a.y * b.x, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z }
}

// v rotated by the unit quaternion q, glm's q * v.
fn rotate<T>(q: quat<T>, v: vec3<T>) -> vec3<T> {
    let u = vec3<T> { q.x, q.y, q.z };
    let t = cross(u, v) * 2.0;
    v + t * q.w + cross(u, t)
}

// glm's angleAxis: `angle` radians about `axis`, counterclockwise as
// rotate(axis, angle) is. The axis need not be unit length.
fn angle_axis<T>(angle: T, axis: vec3<T>) -> quat<T> {
    let a = normalize(axis) * sin(angle * 0.5);
    quat<T> { a.x, a.y, a.z, cos(angle * 0.5) }
}

// The angle in [0, 2 PI] and unit axis of the unit quaternion q, glm's angle
// and axis; x for the axis of no rotation. From atan2 of the vector part's
// length, which keeps a small angle's precision where acos(w) loses it.
fn to_angle_axis<T>(q: quat<T>) -> T, vec3<T> {
    let v = vec3<T> { q.x, q.y, q.z };
    let s = length(v);
    if s == 0.0 {
        return 2.0 * atan2(s, q.w), vec3<T> { 1.0, 0.0, 0.0 };
    }
    return 2.0 * atan2(s, q.w), v / s;
}

// glm's rotation: the shortest rotation taking the direction `from` to the
// direction `to`, about some axis perpendicular to `from` when they are
// opposite. Neither need be unit length.
fn rotation<T>(from: vec3<T>, to: vec3<T>) -> quat<T> {
    let a = normalize(from);
    let b = normalize(to);
    // Half the rotation takes a to h, halfway between a and b, so q is
    // (a x h, a . h). w is |a + b| / 2, a . h for unit a and b, which keeps
    // its precision near opposite where a . h loses it to a's and b's
    // rounding off unit length; normalizing restores the length that
    // rounding takes from a x h.
    let sum = a + b;
    if length_sq(sum) < 0.000000000001 {
        var axis = cross(vec3<T> { 0.0, 0.0, 1.0 }, a);
        if length_sq(axis) < 0.000001 {
            axis = cross(vec3<T> { 1.0, 0.0, 0.0 }, a);
        }
        return angle_axis(PI, axis);
    }
    let h = normalize(sum);
    let v = cross(a, h);
    normalize(quat<T> { v.x, v.y, v.z, length(sum) * 0.5 })
}

// glm's quatLookAtRH: the rotation that turns -z toward `direction`, with y
// toward `up`, as a camera looking down `direction` is turned. NaN where
// `up` is parallel to `direction`.
fn quat_look_at<T>(direction: vec3<T>, up: vec3<T>) -> quat<T> {
    let back = -normalize(direction);
    let right = normalize(cross(up, back));
    quat_cast([right, cross(back, right), back])
}

// Linear interpolation, normalized and the shorter way round: cheaper than
// slerp, and as good for small steps, though not at constant speed.
fn nlerp<T>(a: quat<T>, b: quat<T>, t: T) -> quat<T> {
    var e = b;
    if dot(a, b) < 0.0 { e = -b; }
    normalize(a + (e - a) * t)
}

// Spherical interpolation, the shorter way round, at constant angular speed.
fn slerp<T>(a: quat<T>, b: quat<T>, t: T) -> quat<T> {
    var e = b;
    var c = dot(a, b);
    if c < 0.0 {
        e = -b;
        c = -c;
    }
    if c > 0.9995 {
        return normalize(a + (e - a) * t);
    }
    let theta = acos(c);
    (a * sin((1.0 - t) * theta) + e * sin(t * theta)) / sin(theta)
}

// glm's quat(eulerAngles): pitch about x, then yaw about y, then roll about
// z, each in radians.
fn from_euler<T>(e: vec3<T>) -> quat<T> {
    let cx = cos(e.x * 0.5);
    let cy = cos(e.y * 0.5);
    let cz = cos(e.z * 0.5);
    let sx = sin(e.x * 0.5);
    let sy = sin(e.y * 0.5);
    let sz = sin(e.z * 0.5);
    quat<T> { sx * cy * cz - cx * sy * sz, cx * sy * cz + sx * cy * sz, cx * cy * sz - sx * sy * cz,
              cx * cy * cz + sx * sy * sz }
}

// glm's eulerAngles, the inverse of from_euler: pitch, yaw and roll of the
// unit quaternion q, with yaw in [-PI/2, PI/2]. At a yaw of +-PI/2 pitch and
// roll turn about the same axis, and only their difference or sum is
// fixed: how it splits between them follows rounding. Pitch and yaw are
// solved after roll, from the matrix with roll's turn taken out, so the
// three always rebuild q's rotation, there too (glm's can be far off).
fn euler_angles<T>(q: quat<T>) -> vec3<T> {
    // m is Rz(roll) Ry(yaw) Rx(pitch); m[c].r is row r of column c.
    let m = mat3_cast(q);
    let roll = atan2(m[0].y, m[0].x);
    let c = cos(roll);
    let s = sin(roll);
    let yaw = atan2(-m[0].z, c * m[0].x + s * m[0].y);
    let pitch = atan2(s * m[2].x - c * m[2].y, c * m[1].y - s * m[1].x);
    vec3<T> { pitch, yaw, roll }
}

// glm's mat3_cast and mat4_cast: the rotation matrix of the unit quaternion q.
fn mat3_cast<T>(q: quat<T>) -> vec3<T>[3] {
    let xx = q.x * q.x;
    let yy = q.y * q.y;
    let zz = q.z * q.z;
    let xy = q.x * q.y;
    let xz = q.x * q.z;
    let yz = q.y * q.z;
    let wx = q.w * q.x;
    let wy = q.w * q.y;
    let wz = q.w * q.z;
    [vec3<T> { 1.0 - 2.0 * (yy + zz), 2.0 * (xy + wz), 2.0 * (xz - wy) },
     vec3<T> { 2.0 * (xy - wz), 1.0 - 2.0 * (xx + zz), 2.0 * (yz + wx) },
     vec3<T> { 2.0 * (xz + wy), 2.0 * (yz - wx), 1.0 - 2.0 * (xx + yy) }]
}
fn mat4_cast<T>(q: quat<T>) -> vec4<T>[4] { to4x4(mat3_cast(q)) }

// The transform that scales by s, rotates by the unit quaternion q, then
// moves by t: mul(translate(t), mul(mat4_cast(q), scale(s))), with no
// products. glm's recompose, without its skew and perspective.
fn compose<T>(t: vec3<T>, q: quat<T>, s: vec3<T>) -> vec4<T>[4] {
    let r = mat3_cast(q);
    let x = r[0] * s.x;
    let y = r[1] * s.y;
    let z = r[2] * s.z;
    [vec4<T> { x.x, x.y, x.z, 0.0 }, vec4<T> { y.x, y.y, y.z, 0.0 }, vec4<T> { z.x, z.y, z.z, 0.0 },
     vec4<T> { t.x, t.y, t.z, 1.0 }]
}

// glm's quat_cast: the unit quaternion of the rotation matrix m (its upper
// left for a 4x4), q or -q, both the same rotation. m must be a rotation
// alone: a model matrix's scale gives a quaternion that is not unit length.
fn quat_cast<T>(m: vec3<T>[3]) -> quat<T> {
    // Shepperd's method: divide by the largest of the four candidates.
    let m00 = m[0].x;
    let m11 = m[1].y;
    let m22 = m[2].z;
    let trace = m00 + m11 + m22;
    if trace > 0.0 {
        let s = sqrt(trace + 1.0) * 2.0;
        return quat<T> { (m[1].z - m[2].y) / s, (m[2].x - m[0].z) / s, (m[0].y - m[1].x) / s, s * 0.25 };
    }
    if m00 > m11 && m00 > m22 {
        let s = sqrt(1.0 + m00 - m11 - m22) * 2.0;
        return quat<T> { s * 0.25, (m[1].x + m[0].y) / s, (m[2].x + m[0].z) / s, (m[1].z - m[2].y) / s };
    }
    if m11 > m22 {
        let s = sqrt(1.0 + m11 - m00 - m22) * 2.0;
        return quat<T> { (m[1].x + m[0].y) / s, s * 0.25, (m[2].y + m[1].z) / s, (m[2].x - m[0].z) / s };
    }
    let s = sqrt(1.0 + m22 - m00 - m11) * 2.0;
    quat<T> { (m[2].x + m[0].z) / s, (m[2].y + m[1].z) / s, s * 0.25, (m[0].y - m[1].x) / s }
}
fn quat_cast<T>(m: vec4<T>[4]) -> quat<T> { quat_cast(to3x3(m)) }
)GOOSE10";
static constexpr char stdlib_11[]=R"GOOSE11(// Regular expressions (docs/stdlib.md), with the syntax and the semantics of
// the Rust `regex` crate: leftmost-first matching (the earliest match wins,
// and among the matches starting there the alternatives and repetitions are
// preferred in pattern order, `*?` and friends being lazy), unanchored
// search, and non-overlapping iteration.
//
// A pattern is parsed into a syntax tree and compiled to a Thompson NFA, the
// program, built in the shapes the crate's compiler builds, on which the
// order of preference depends. From it `compile` builds complete DFAs once,
// up front: a forward one, which finds where the leftmost-first match ends,
// and one over the reversed pattern, which walks back from that end to
// where the match starts. A search is then one table lookup per byte, and
// whenever the forward DFA is back in its start state a skip loop passes
// over the text where no match can start: one that tests two of the
// leading bytes every match has, or one that looks for a rare byte inside
// every match and walks back from it. Capture groups, which a DFA cannot
// see, come from their fixed places in the match where the pattern gives
// them one, and from a backtracker that runs over the match alone where not.
//
// The engine works on bytes: classes, `\d`, `\w`, `\s` and case folding are
// ASCII, which is what the crate's Unicode classes come to on ASCII text.
// Not supported: anchors and word boundaries (`^ $ \A \z \b \B`), class
// set operations, and patterns too large to compile: whose programs would
// need more than MAX_INSTS instructions, or whose DFAs more than MAX_STATES
// states or more than MAX_WORK steps to build.
//
// Known differences: the crate factors a prefix that every alternative
// shares out of an alternation, `a*ab|a*c?` becoming `a*(?:ab|c?)`, which
// changes the leftmost-first match where that prefix can repeat (on "aab"
// the crate matches "aa"); here the pattern means what it says, as in Perl
// and RE2. And where the last groups of a pattern lie under a `{0}`, the
// crate leaves them out of a match's groups, where here they are there and
// take no part.

namespace regex;

import std;
import dictionary;

let MAX_STATES = 10000;     // per DFA
let MAX_WORK = 50000000;    // per DFA: its states' threads times its columns
let MAX_INSTS = 10000;      // per program
let MAX_PREFIX = 8;         // leading byte positions the prefix test considers
let MAX_REPEAT = 1000;      // the largest count a {n,m} may give

// --- the syntax tree ---------------------------------------------------------

// A node of the parsed pattern; children are indices into the node pool.
enum Node {
    Empty,
    Bytes { set: i32 },                                     // one byte of the set
    Cat { first: i32, second: i32 },
    Alt { first: i32, second: i32 },                        // first preferred
    Repeat { sub: i32, min: i32, max: i32, greedy: bool },  // max -1: unbounded
    Group { sub: i32, index: i32 },                         // a capture group
}

// --- the program ---------------------------------------------------------------

// An NFA instruction. A program is built back to front, from the match
// instruction at 0, so an instruction's successors are already in place
// when it is added; a loop patches its head afterwards.
enum Inst {
    Byte { set: i32, next: i32 },           // consume one byte of the set
    Split { first: i32, second: i32 },      // fork; the first thread is preferred
    Save { slot: i32, next: i32 },          // record the position in a capture slot
    Match,
}

// A DFA over byte classes. States are numbered with the dead state first,
// then the match states, then, where a skip strategy takes over there, the
// start state, so a single comparison against `special` finds every state
// the search loop must look at. A state number is premultiplied by the
// number of classes: it is the offset of the state's row in `trans`.
struct Dfa { start: i32, match_end: i32, special: i32, trans: i32[] }

// How a search gets past text where no match can start, whenever the
// forward DFA is in its start state: by the prefix test, by the inner byte,
// or not at all.
enum Skip { Scan, Prefix, Inner }

// The prefix test: every match is at least `len` bytes long, and its bytes
// at offsets `at1` and `at2` lie in `set1` and `set2`, so a match can only
// start where both hold. at1 <= at2.
struct Prefilter { len: i64, at1: i64, at2: i64, set1: ByteSet, set2: ByteSet }

// Where a capture group lies in every match, if that is fixed: its start
// `start` bytes after the start of the match, or before its end with
// `start_back`, and likewise its end; -1 if not fixed.
struct Place { start: i64, start_back: bool, end: i64, end_back: bool }

struct Regex {
    groups:   i64,          // capture groups, group 0 being the whole match
    nullable: bool,         // whether the empty string matches
    placed:   bool,         // whether every group has a fixed place
    entry:    i32,          // where the program starts an anchored match
    classes:  u8[256],      // byte -> its column in the DFAs
    skip:     Skip,
    filter:   Prefilter,
    // The inner byte: every match has a byte of `inner` right after a part
    // that holds none, so a match can only start where the reverse DFA of
    // that part, `before`, run back from such a byte, matches.
    inner:  ByteSet,
    fwd:    Dfa,            // unanchored and leftmost-first: finds match ends
    rev:    Dfa,            // the reversed pattern, anchored: finds match starts
    before: Dfa,
    places: Place[],
    prog:   Inst[],
    sets:   (bool[256])[],
}

// --- byte sets -----------------------------------------------------------------

fn add_range(s: bool[256]&, lo: u8, hi: u8) {
    for b in (lo as i64)..(hi as i64) + 1 { s[b] = true; }
}

// Adds the other case of every ASCII letter in the set.
fn fold_case(s: bool[256]&) {
    for b in ('A' as i64)..('Z' as i64) + 1 {
        let lower = b + 32;
        if s[b] || s[lower] { s[b] = true; s[lower] = true; }
    }
}

// The set of \d, \w or \s (named by the escape letter's lower case), or of
// their complements \D, \W and \S, added to s. False for any other letter.
fn add_perl_class(s: bool[256]&, c: u8) -> bool {
    var t: bool[256] = [false; 256];
    let lower = if c >= 'A' && c <= 'Z' { c + 32 } else { c };
    if lower == 'd' {
        add_range(t, '0', '9');
    } else if lower == 'w' {
        add_range(t, 'a', 'z');
        add_range(t, 'A', 'Z');
        add_range(t, '0', '9');
        t['_'] = true;
    } else if lower == 's' {
        add_range(t, '\t', '\r');       // \t \n \v \f \r
        t[' '] = true;
    } else {
        return false;
    }
    let negated = c != lower;
    for b in 256 { if t[b] != negated { s[b] = true; } }
    return true;
}

// The byte a one-character escape stands for: a control character, or an
// ASCII punctuation character taken literally. -1 for anything else.
fn escaped_byte(c: u8) -> i64 {
    if c == 'n' { return '\n'; }
    if c == 't' { return '\t'; }
    if c == 'r' { return '\r'; }
    if c == 'f' { return 0x0c; }
    if c == 'v' { return 0x0b; }
    if c >= 0x21 && c < 0x7f && !ascii::is_alnum(c) { return c; }
    return -1;
}

// --- compiling -------------------------------------------------------------------

// Compiles a pattern. A syntax error, or a pattern too large to compile,
// aborts with a message saying what and where, as unwrapping the crate's
// Regex::new would.
fn compile(pattern: u8[:]) -> Regex {
    var err: u8[>..] = [];
    return build(pattern, err, true);
}

// Compiles a pattern that may be malformed: a syntax error, or a pattern too
// large to compile, appends its message to `err` and gives a regex that
// matches nothing.
fn compile(pattern: u8[:], err: u8[>..]&) -> Regex { build(pattern, err, false) }

// A regex that matches nothing, as compile gives for a malformed pattern:
// its forward DFA starts in the dead state.
fn nothing() -> Regex {
    let dead = Dfa { start: 0, match_end: 1, special: 1, trans: [0] };
    let none: ByteSet = byte_set([false; 256]);
    return Regex {
        groups: 1, nullable: false, placed: false, entry: 0, classes: [0; 256], skip: Skip.Scan,
        filter: Prefilter { len: 0, at1: 0, at2: 0, set1: none, set2: none }, inner: none,
        fwd:    dead, rev: dead, before: dead, places: [], prog: [Inst.Match], sets: [],
    };
}

fn build(pattern: u8[:], err: u8[>..]&, aborts: bool) -> Regex {
    var nodes: Node[>..]        = [];
    var sets:  (bool[256])[>..] = [];
    var pos = 0;
    var fold = false;           // (?i): letters match either case
    var dot_nl = false;         // (?s): `.` matches a newline too
    var groups = 1;

    // Ends the compile at an error: aborts with the message where `aborts`
    // says so, and otherwise appends it to `err` and returns a regex that
    // matches nothing. The result type lets the parsing functions return it.
    fn stop(message: u8[:]) -> i32 {
        if aborts { abort(message); }
        err.append(message);
        return nothing() from build;
    }
    fn fail_at(what: u8[:], at: i64) -> i32 { stop(str("regex: ", what, " at offset ", at, " in ", pattern)) }
    fn fail(what: u8[:]) -> i32 { fail_at(what, pos) }

    fn add(n: Node) -> i32 {
        nodes.push(n);
        return (nodes.len - 1) as i32;
    }

    fn add_bytes(s: bool[256]) -> i32 {
        sets.push(s);
        return add(Node.Bytes { set: (sets.len - 1) as i32 });
    }

    fn more() -> bool { pos < pattern.len }

    fn literal(c: u8) -> i32 {
        var s: bool[256] = [false; 256];
        s[c] = true;
        if fold { fold_case(s); }
        return add_bytes(s);
    }

    // A decimal count of a repetition.
    fn number() -> i32 {
        let start = pos;
        var v = 0;
        while more() && ascii::is_digit(pattern[pos]) {
            v = v * 10 + (pattern[pos] - '0');
            guard v <= MAX_REPEAT else { return fail("repetition count too large"); }
            pos++;
        }
        guard pos > start else { return fail("expected a repetition count"); }
        return v as i32;
    }

    // The byte of an escape whose backslash is behind us, \xNN included.
    // Errors name the backslash.
    fn escape_byte() -> u8 {
        let at = pos - 1;
        guard more() else { return fail_at("trailing backslash", at) as! u8; }
        let c = pattern[pos];
        pos++;
        if c == 'x' {
            guard pos + 2 <= pattern.len && ascii::hex_value(pattern[pos]) >= 0 && ascii::hex_value(pattern[pos + 1]) >= 0 else {
                return fail_at("bad \\x escape", at) as! u8;
            }
            let v = ascii::hex_value(pattern[pos]) * 16 + ascii::hex_value(pattern[pos + 1]);
            pos += 2;
            return v as u8;
        }
        let b = escaped_byte(c);
        guard b >= 0 else { return fail_at("unsupported escape", at) as! u8; }
        return b as u8;
    }

    // A class, its `[` behind us: bytes, ranges and Perl classes, maybe
    // negated. A `]` first, or a `-` first or last, is literal.
    fn class() -> i32 {
        var s: bool[256] = [false; 256];
        var negated = false;
        if more() && pattern[pos] == '^' { negated = true; pos++; }
        var first = true;
        loop {
            guard more() else { return fail("unclosed class"); }
            let c = pattern[pos];
            if c == ']' && !first { pos++; break; }
            first = false;
            guard c != '[' else { return fail("nested classes are not supported"); }
            guard !((c == '&' || c == '-' || c == '~') && pos + 1 < pattern.len && pattern[pos + 1] == c) else {
                return fail("class set operations are not supported");
            }
            pos++;
            var lo = c;
            if c == '\\' {
                if more() && add_perl_class(s, pattern[pos]) { pos++; continue; }
                lo = escape_byte();
            }
            if pos + 1 < pattern.len && pattern[pos] == '-' && pattern[pos + 1] != ']' {
                pos++;
                guard pattern[pos] != '-' else { return fail("class set operations are not supported"); }
                var hi = pattern[pos];
                pos++;
                if hi == '\\' { hi = escape_byte(); }
                guard hi >= lo else { return fail("bad class range"); }
                add_range(s, lo, hi);
            } else {
                s[lo] = true;
            }
        }
        if fold { fold_case(s); }
        if negated { for &x in s { x = !x; } }
        return add_bytes(s);
    }

    // An escape outside a class.
    fn escape() -> i32 {
        var s: bool[256] = [false; 256];
        if more() && add_perl_class(s, pattern[pos]) {
            pos++;
            return add_bytes(s);
        }
        return literal(escape_byte());
    }

    // A group, its `(` behind us: capturing, non-capturing `(?:...)`, with
    // flags `(?i:...)`, or a bare flag setting `(?i)`, which holds to the end
    // of the group around it.
    recursive fn group() -> i32 {
        let outer_fold = fold;
        let outer_dot = dot_nl;
        var index = -1;
        if more() && pattern[pos] == '?' {
            pos++;
            if more() && (pattern[pos] == '<' || pattern[pos] == 'P') {
                // a named group: the name does not matter here
                while more() && pattern[pos] != '>' { pos++; }
                guard more() else { return fail("unclosed group name"); }
                pos++;
                index = groups;
                groups++;
            } else {
                var on = true;
                loop {
                    guard more() else { return fail("unclosed group"); }
                    let c = pattern[pos];
                    pos++;
                    if c == ')' { return add(Node.Empty); }
                    if c == ':' { break; }
                    if c == '-' { on = false; }
                    else if c == 'i' { fold = on; }
                    else if c == 's' { dot_nl = on; }
                    else { return fail_at("unsupported flag", pos - 1); }
                }
            }
        } else {
            index = groups;
            groups++;
        }
        let body = parse_alt();
        guard more() && pattern[pos] == ')' else { return fail("unclosed group"); }
        pos++;
        fold = outer_fold;
        dot_nl = outer_dot;
        if index < 0 { return body; }
        return add(Node.Group { sub: body, index: index as i32 });
    }

    recursive fn parse_atom() -> i32 {
        let c = pattern[pos];
        guard c != '*' && c != '+' && c != '?' && c != '{' else { return fail("nothing to repeat"); }
        guard c != '^' && c != '$' else { return fail("anchors are not supported"); }
        pos++;
        if c == '(' { return group(); }
        if c == '[' { return class(); }
        if c == '\\' { return escape(); }
        if c == '.' {
            var s: bool[256] = [true; 256];
            if !dot_nl { s['\n'] = false; }
            return add_bytes(s);
        }
        return literal(c);
    }

    // An atom and the repetition operators after it.
    recursive fn parse_repeat() -> i32 {
        var sub = parse_atom();
        while more() {
            let c = pattern[pos];
            var min: i32 = 0;
            var max: i32 = -1;
            if c == '*' {
                pos++;
            } else if c == '+' {
                min = 1;
                pos++;
            } else if c == '?' {
                max = 1;
                pos++;
            } else if c == '{' {
                pos++;
                min = number();
                max = min;
                if more() && pattern[pos] == ',' {
                    pos++;
                    max = if more() && pattern[pos] == '}' { -1 } else { number() };
                }
                guard more() && pattern[pos] == '}' else { return fail("unclosed repetition"); }
                guard max < 0 || max >= min else { return fail("bad repetition range"); }
                pos++;
            } else {
                break;
            }
            var greedy = true;
            if more() && pattern[pos] == '?' { greedy = false; pos++; }
            sub = add(Node.Repeat { sub: sub, min: min, max: max, greedy: greedy });
        }
        return sub;
    }

    recursive fn parse_cat() -> i32 {
        var seq = -1;
        while more() && pattern[pos] != '|' && pattern[pos] != ')' {
            let item = parse_repeat();
            seq = if seq < 0 { item } else { add(Node.Cat { first: seq as i32, second: item }) };
        }
        if seq < 0 { return add(Node.Empty); }
        return seq as i32;
    }

    recursive fn parse_alt() -> i32 {
        let first = parse_cat();
        if more() && pattern[pos] == '|' {
            pos++;
            let second = parse_alt();
            return add(Node.Alt { first: first, second: second });
        }
        return first;
    }

    fn push(prog: Inst[>..]&, i: Inst) -> i32 {
        if prog.len >= MAX_INSTS { stop(str("regex: the pattern is too large: ", pattern)); }
        prog.push(i);
        return (prog.len - 1) as i32;
    }

    // A repetition's choice between another round of `body` and leaving.
    fn choice(greedy: bool, body: i32, exit: i32) -> Inst {
        if greedy { Inst.Split { first: body, second: exit } } else { Inst.Split { first: exit, second: body } }
    }

    // Whether node n can match the empty string.
    recursive fn nullable(n: i32) -> bool {
        match nodes[n] {
            Empty => true,
            Bytes => false,
            Cat c => nullable(c.first) && nullable(c.second),
            Alt a => nullable(a.first) || nullable(a.second),
            Group g => nullable(g.sub),
            Repeat r => r.min == 0 || nullable(r.sub),
        }
    }

    // Node n's instructions, continuing at `next`; returns their entry. The
    // reversed program matches the reversed strings and records no groups.
    recursive fn emit(prog: Inst[>..]&, n: i32, next: i32, reverse: bool) -> i32 {
        match nodes[n] {
            Empty => { return next; },
            Bytes b => { return push(prog, Inst.Byte { set: b.set, next: next }); },
            Cat c => {
                if reverse { return emit(prog, c.second, emit(prog, c.first, next, reverse), reverse); }
                return emit(prog, c.first, emit(prog, c.second, next, reverse), reverse);
            },
            Alt a => {
                let first = emit(prog, a.first, next, reverse);
                let second = emit(prog, a.second, next, reverse);
                return push(prog, Inst.Split { first: first, second: second });
            },
            Group g => {
                if reverse { return emit(prog, g.sub, next, reverse); }
                let close = push(prog, Inst.Save { slot: 2 * g.index + 1, next: next });
                let body = emit(prog, g.sub, close, reverse);
                return push(prog, Inst.Save { slot: 2 * g.index, next: body });
            },
            // The shapes the regex crate's compiler gives repetitions: which
            // thread a leftmost-first match prefers depends on them where the
            // repeated expression can match the empty string.
            Repeat r => {
                var t = next;
                if r.max >= 0 {
                    // x{2,4} is xx(x(x)?)?
                    for k in r.max - r.min {
                        t = push(prog, choice(r.greedy, emit(prog, r.sub, t, reverse), next));
                    }
                    for k in r.min { t = emit(prog, r.sub, t, reverse); }
                    return t;
                }
                // x{n,} is x{n-1} and then x looping back to itself; x* is a
                // loop, or (x+)? where x can match the empty string.
                let head = push(prog, Inst.Match);      // patched below
                let body = emit(prog, r.sub, head, reverse);
                prog[head] = choice(r.greedy, body, next);
                if r.min == 0 {
                    if nullable(r.sub) { return push(prog, choice(r.greedy, body, next)); }
                    return head;
                }
                t = body;
                for k in r.min - 1 { t = emit(prog, r.sub, t, reverse); }
                return t;
            },
        }
    }

    // The length every match of node n has, or -1 if it varies.
    recursive fn fixed_len(n: i32) -> i64 {
        match nodes[n] {
            Empty => 0,
            Bytes => 1,
            Cat c => {
                let a = fixed_len(c.first);
                let b = fixed_len(c.second);
                if a < 0 || b < 0 { -1 } else { a + b }
            },
            Alt a => {
                let x = fixed_len(a.first);
                if x == fixed_len(a.second) { x } else { -1 }
            },
            Repeat r => {
                let x = fixed_len(r.sub);
                if r.min == r.max && x >= 0 { x * r.min } else { -1 }
            },
            Group g => fixed_len(g.sub),
        }
    }

    // Adds every byte node n can consume to s.
    recursive fn alphabet(n: i32, s: bool[256]&) {
        match nodes[n] {
            Empty => {},
            Bytes b => { for c in 256 { if sets[b.set][c] { s[c] = true; } } },
            Cat c => { alphabet(c.first, s); alphabet(c.second, s); },
            Alt a => { alphabet(a.first, s); alphabet(a.second, s); },
            Repeat r => { if r.max != 0 { alphabet(r.sub, s); } },
            Group g => { alphabet(g.sub, s); },
        }
    }

    // Adds the bytes a match of node n can start with to s; true if it can
    // be empty, so that what follows it can start the match as well.
    recursive fn first_bytes(n: i32, s: bool[256]&) -> bool {
        match nodes[n] {
            Empty => true,
            Bytes b => {
                for c in 256 { if sets[b.set][c] { s[c] = true; } }
                false
            },
            Cat c => if first_bytes(c.first, s) { first_bytes(c.second, s) } else { false },
            Alt a => {
                let x = first_bytes(a.first, s);
                let y = first_bytes(a.second, s);
                x || y
            },
            Repeat r => {
                if r.max == 0 { return true; }
                let empty = first_bytes(r.sub, s);
                empty || r.min == 0
            },
            Group g => first_bytes(g.sub, s),
        }
    }

    // The nodes a concatenation is made of, in order.
    recursive fn flatten(n: i32, out: i32[>..]&) {
        match nodes[n] {
            Cat c => { flatten(c.first, out); flatten(c.second, out); },
            _ => { out.push(n); },
        }
    }

    // Records the place of each group that every match of node n holds at
    // a fixed distance from the match's ends: n spans the match but for
    // `head` bytes at its start and `tail` at its end, each -1 if unknown.
    // Groups under an alternation or a repetition are left out: they need
    // not take part in a match, or take part more than once.
    recursive fn place(n: i32, head: i64, tail: i64, places: Place[>..]&) {
        match nodes[n] {
            Cat c => {
                let a = fixed_len(c.first);
                let b = fixed_len(c.second);
                place(c.first, head, if tail >= 0 && b >= 0 { tail + b } else { -1 }, places);
                place(c.second, if head >= 0 && a >= 0 { head + a } else { -1 }, tail, places);
            },
            Group g => {
                let len = fixed_len(g.sub);
                var p = Place { start: -1, start_back: false, end: -1, end_back: false };
                if head >= 0 {
                    p.start = head;
                } else if tail >= 0 && len >= 0 {
                    p.start = tail + len;
                    p.start_back = true;
                }
                if tail >= 0 {
                    p.end = tail;
                    p.end_back = true;
                } else if head >= 0 && len >= 0 {
                    p.end = head + len;
                }
                places[g.index] = p;
                place(g.sub, head, tail, places);
            },
            _ => {},
        }
    }

    let root = parse_alt();
    if more() { fail("unmatched )"); }

    var prog:  Inst[>..] = [];
    var rprog: Inst[>..] = [];
    let top = add(Node.Group { sub: root, index: 0 });
    let entry = emit(prog, top, push(prog, Inst.Match), false);
    let rentry = emit(rprog, root, push(rprog, Inst.Match), true);

    // The unanchored start: (?s:.)*? ahead of the pattern, lowest priority.
    sets.push([true; 256]);
    let head = push(prog, Inst.Match);
    let any = push(prog, Inst.Byte { set: (sets.len - 1) as i32, next: head });
    prog[head] = Inst.Split { first: entry, second: any };

    // The prefix test, and the inner byte: of the sets of bytes that can
    // start the rest of the pattern after a leading part of its
    // concatenation, the rarest one the leading part cannot consume.
    let prefix = prefix_sets(prog, sets, entry);
    let filter, filter_share = choose_filter(prefix);
    var items: i32[>..] = [];
    flatten(root, items);
    var inner: bool[256] = [false; 256];
    var inner_share = 1.0;
    var inner_at = -1;
    for t in 1..items.len {
        var before: bool[256] = [false; 256];
        for k in t { alphabet(items[k], before); }
        var start: bool[256] = [false; 256];
        var empty = true;
        for k in t..items.len {
            if !first_bytes(items[k], start) { empty = false; break; }
        }
        var share = 0.0;
        var disjoint = !empty;
        for c in 256 {
            if start[c] {
                share += frequency(c as u8) / 100.0;
                if before[c] { disjoint = false; }
            }
        }
        if disjoint && share < inner_share { inner = start; inner_share = share; inner_at = t; }
    }
    // A skip loop pays where it lets through under a tenth of the
    // positions; the inner byte, each of whose hits costs a backward scan,
    // is taken only where it is several times rarer than the prefix test.
    var skip = Skip.Scan;
    var bprog: Inst[>..] = [];
    var bentry = push(bprog, Inst.Match);
    if prefix.len > 0 && inner_at > 0 && inner_share < 0.1 && inner_share * 4.0 < filter_share {
        skip = Skip.Inner;
        var part = items[0];
        for k in 1..inner_at { part = add(Node.Cat { first: part, second: items[k] }); }
        bentry = emit(bprog, part, bentry, true);
    } else if filter_share < 0.1 {
        skip = Skip.Prefix;
    }

    var places: Place[>..] = [];
    places.resize(groups, Place { start: -1, start_back: false, end: -1, end_back: false });
    place(top, 0, 0, places);
    var placed = true;
    for p in places { if p.start < 0 || p.end < 0 { placed = false; } }

    let classes = byte_classes(sets);
    let scans = skip != Skip.Scan;
    var too_big = false;
    let re = Regex {
        groups:   groups,
        nullable: prefix.len == 0,
        placed:   placed,
        entry:    entry,
        classes:  classes,
        skip:     skip,
        filter:   filter,
        inner:    byte_set(inner),
        fwd:      build_dfa(prog, sets, classes, head, true, scans, too_big),
        rev:      build_dfa(rprog, sets, classes, rentry, false, false, too_big),
        before:   build_dfa(bprog, sets, classes, bentry, false, false, too_big),
        places:   copy(places),
        prog:     copy(prog),
        sets:     copy(sets),
    };
    if too_big { stop(str("regex: the pattern's DFA would be too large: ", pattern)); }
    return re;
}

// --- analysis --------------------------------------------------------------------

// The bytes each of a match's leading positions can hold: element j is the
// set of bytes at offset j, for every offset a match always reaches (up to
// MAX_PREFIX of them). Empty when the empty string matches.
fn prefix_sets(prog: Inst[:], sets: (bool[256])[:], entry: i32) -> (bool[256])[>..] {
    var out:   (bool[256])[>..] = [];
    var front: i32[>..]         = []; // the Byte instructions a thread can be at
    var next:  i32[>..]         = [];
    var seen:  i32[>..]         = [];
    seen.resize(prog.len, -1);
    var round: i32       = 0;
    var stack: i32[>..<] = [];

    // Adds the Byte instructions pc leads to without consuming a byte to
    // `next`; true if it can reach a match that way.
    fn reach(pc0: i32) -> bool {
        var matched = false;
        stack.push(pc0);
        while stack.len > 0 {
            let pc = stack.pop();
            if seen[pc] == round { continue; }
            seen[pc] = round;
            match prog[pc] {
                Byte => next.push(pc),
                Split sp => { stack.push(sp.second); stack.push(sp.first); },
                Save sv => stack.push(sv.next),
                Match => { matched = true; },
            }
        }
        return matched;
    }

    if reach(entry) { return out; }
    while out.len < MAX_PREFIX {
        front.clear();
        front.append(next);
        next.clear();
        round++;
        var s: bool[256] = [false; 256];
        var matched = false;
        for pc in front {
            match prog[pc] {
                Byte b => {
                    for c in 256 { if sets[b.set][c] { s[c] = true; } }
                    if reach(b.next) { matched = true; }
                },
                _ => {},
            }
        }
        out.push(s);
        if matched { break; }
    }
    return out;
}

// A rough share, in percent, of a byte in typical text, prose, code and
// data alike: the digits rank with the letters, as in the byte-frequency
// table the regex crate picks its prefilter bytes by.
fn frequency(b: u8) -> f64 {
    if b == ' ' { return 15.0; }
    if b >= 'a' && b <= 'z' { return if position("etaoinsrhl", b) >= 0 { 5.0 } else { 1.0 }; }
    if b >= '0' && b <= '9' { return 2.0; }
    if b >= 'A' && b <= 'Z' { return 0.5; }
    if b == '\n' || position(""".,-/:;"'()=_""", b) >= 0 { return 1.0; }
    if b > ' ' && b < 0x7f { return 0.2; }
    return 0.05;
}

// The prefix test for these prefix sets: the pair of positions, or the one
// position, whose bytes are rarest by `frequency`, and the share of
// positions it is expected to let through.
fn choose_filter(prefix: (bool[256])[:]) -> Prefilter, f64 {
    var share: f64[>..] = [];
    for &s in prefix {
        var f = 0.0;
        for b in 256 { if s[b] { f += frequency(b as u8); } }
        share.push(f / 100.0);
    }
    var best = 1.0;
    var at1 = 0;
    var at2 = 0;
    for j in prefix.len {
        for k in j..prefix.len {
            let p = if j == k { share[j] } else { share[j] * share[k] };
            if p < best { best = p; at1 = j; at2 = k; }
        }
    }
    guard prefix.len > 0 else {
        let none = byte_set([false; 256]);
        return Prefilter { len: 0, at1: 0, at2: 0, set1: none, set2: none }, 1.0;
    }
    return Prefilter { len: prefix.len, at1: at1, at2: at2, set1: byte_set(prefix[at1]),
                       set2: byte_set(prefix[at2]) }, best;
}

// The byte classes of a program's sets: two bytes share a class when every
// set treats them alike, so a DFA needs a column per class rather than per
// byte. Classes are numbered in the order of their first byte.
fn byte_classes(sets: (bool[256])[:]) -> u8[256] {
    var classes: u8[256] = [0; 256];
    for &s in sets {
        var split: i32[512] = [-1; 512];    // (class, in s) -> refined class
        var n:     i32      = 0;
        for b in 256 {
            let k = classes[b] as i64 * 2 + (if s[b] { 1 } else { 0 });
            if split[k] < 0 { split[k] = n; n++; }
            classes[b] = split[k] as u8;
        }
    }
    return classes;
}

// --- the DFAs ----------------------------------------------------------------------

// The DFA of a program, by subset construction. A state is the
// priority-ordered list of the Byte instructions its threads wait at, and
// whether a thread has matched. With `leftmost` the list ends at the first
// match, which drops every thread of lower priority, as leftmost-first
// semantics wants; without it every thread runs on, so that the reverse DFA
// sees each place a match can start. `skip_start` makes the start state
// special, for a search that hands it to a skip loop. A DFA that would be too
// large to build sets `too_big` and comes back empty.
fn build_dfa(prog: Inst[:], sets: (bool[256])[:], classes: u8[256], start_pc: i32,
             leftmost: bool, skip_start: bool, too_big: bool&) -> Dfa {
    var reps: u8[>..] = [];         // the first byte of each class
    for b in 256 { if classes[b] == reps.len { reps.push(b as u8); } }
    let stride = reps.len;

    var lists:    i32[>..]  = [];   // every state's instructions, back to back
    var bounds:   i64[>..]  = [0];  // state k's are lists[bounds[k]..bounds[k + 1]]
    var matching: bool[>..] = [];
    var keys:     u8[>..]   = [];   // the same lists, encoded as dictionary keys
    var index = dictionary<const u8[:], i32> {};
    var trans: i32[>..] = [];       // by state index, stride entries per state

    var list: i32[>..] = [];        // the state being made
    var matched = false;
    var probe: u8[>..]  = [];
    var seen:  i32[>..] = [];
    seen.resize(prog.len, -1);
    var round: i32       = 0;
    var stack: i32[>..<] = [];

    // Adds the threads pc leads to without consuming a byte, in priority
    // order; true if a match cut the list short.
    fn follow(pc0: i32) -> bool {
        stack.push(pc0);
        while stack.len > 0 {
            let pc = stack.pop();
            if seen[pc] == round { continue; }
            seen[pc] = round;
            match prog[pc] {
                Byte => list.push(pc),
                Split sp => { stack.push(sp.second); stack.push(sp.first); },
                Save sv => stack.push(sv.next),
                Match => {
                    matched = true;
                    if leftmost { stack.clear(); return true; }
                },
            }
        }
        return false;
    }

    // The state for `list` and `matched`, made if it is new.
    fn intern() -> i32 {
        probe.clear();
        for pc in list { format_uleb(probe, pc); }
        probe.push(if matched { 1 } else { 0 });
        let known = index.get(probe);
        if known { return known; }
        let id = matching.len as i32;
        let k = keys.len;
        keys.append(probe);
        index.insert(keys[k..], id);
        lists.append(list);
        bounds.push(lists.len);
        matching.push(matched);
        guard matching.len <= MAX_STATES && lists.len * stride <= MAX_WORK else {
            too_big = true;
            return Dfa { start: 0, match_end: 1, special: 1, trans: [0] } from build_dfa;
        }
        return id;
    }

    fn begin() {
        list.clear();
        matched = false;
        round++;
    }

    begin();
    intern();                       // 0: the dead state, with no threads
    begin();
    follow(start_pc);
    let start = intern();
    var k = 0;
    while k < matching.len {
        for c in stride {
            begin();
            for at in bounds[k]..bounds[k + 1] {
                match prog[lists[at]] {
                    Byte b => if sets[b.set][reps[c]] && follow(b.next) { break; },
                    _ => {},
                }
            }
            trans.push(intern());
        }
        k++;
    }

    // Renumbered: the dead state, the match states, the start state if it
    // is special, then the rest.
    var order: i32[>..] = [0];
    for s in 1..matching.len { if matching[s] { order.push(s as i32); } }
    let match_end = order.len;
    let start_special = skip_start && !matching[start];
    if start_special { order.push(start); }
    let special = order.len;
    for s in 1..matching.len {
        if !matching[s] && !(start_special && s == start) { order.push(s as i32); }
    }
    var number: i32[>..] = [];
    number.resize(order.len, 0);
    for old, new in order { number[old] = new as i32; }
    let width = stride as i32;
    var table: i32[>..] = [];
    for old in order {
        for c in stride { table.push(number[trans[old * stride + c]] * width); }
    }
    return Dfa {
        start:     number[start] * width,
        match_end: match_end as i32 * width,
        special:   special as i32 * width,
        trans:     copy(table),
    };
}

// --- searching ----------------------------------------------------------------------

// The prefix test's next position at or after i where a match can start;
// text.len if there is none.
fn skip_prefix(f: Prefilter&, text: u8[:], i: i64) -> i64 {
    let fits = text.len - f.len + 1;    // the positions a match fits at
    assert(i >= 0);
    guard i < fits else { return text.len; }
    // The first position from i on whose bytes at1 and at2 on pass the tests.
    let p = if f.at1 == f.at2 { find_any(text[i + f.at1..fits + f.at1], f.set1) }
            else { find_pair(text[i + f.at1..fits + f.at2], f.set1, f.at2 - f.at1, f.set2) };
    return if p >= 0 { i + p } else { text.len };
}

// The inner byte's next position at or after i where a match can start:
// where the part before an inner byte starts, found by running its reverse
// DFA back from the byte, no further than i or than the inner byte before.
fn skip_inner(re: Regex&, text: u8[:], i: i64) -> i64 {
    assert(i >= 0);
    var lo = i;
    var q = i;
    while q < text.len {
        let k = find_any(text[q..], re.inner);
        if k < 0 { break; }
        q += k;
        let s = scan_back(re, re.before, text, lo, q);
        if s >= 0 { return s; }
        q++;
        lo = q;
    }
    return text.len;
}

// Where the search goes on when the forward DFA is in its start state at
// i, which no match starts before: the first position a match can start at.
fn resume(re: Regex&, text: u8[:], i: i64) -> i64 {
    match re.skip {
        Prefix => skip_prefix(re.filter, text, i),
        Inner => skip_inner(re, text, i),
        Scan => i,
    }
}

// The end of the leftmost-first match that starts at or after `at`, or -1.
fn find_end(re: Regex&, text: u8[:], at: i64) -> i64 {
    let trans = re.fwd.trans;
    let start = re.fwd.start;
    let special = re.fwd.special;
    var s = start;
    var last: i64 = -1;
    if re.nullable { last = at; }
    var i = resume(re, text, at);
    while i < text.len {
        s = trans[s + re.classes[text[i]]];
        i++;
        if s < special {
            if s >= re.fwd.match_end {
                // back at the start: no thread is alive but the search's own
                i = resume(re, text, i);
            } else if s == 0 {
                return last;
            } else {
                last = i;
            }
        }
    }
    return last;
}

// Where the reverse DFA d, run back from `end` no further than `lo`, last
// matches: the leftmost start of a match of its pattern that ends at
// `end`; -1 if there is none.
fn scan_back(re: Regex&, d: Dfa&, text: u8[:], lo: i64, end: i64) -> i64 {
    let trans = d.trans;
    let match_end = d.match_end;
    var s = d.start;
    var first: i64 = -1;
    if s < match_end { first = end; }
    assert(lo >= 0 && end <= text.len);
    var i = end;
    while i > lo {
        s = trans[s + re.classes[text[i - 1]]];
        i--;
        if s < match_end {
            if s == 0 { break; }
            first = i;
        }
    }
    return first;
}

// Where the match that ends at `end`, and starts at or after `at`, starts.
fn find_start(re: Regex&, text: u8[:], at: i64, end: i64) -> i64 { scan_back(re, re.rev, text, at, end) }

// The leftmost-first match: where it starts and where it ends; -1, -1 if
// there is none.
fn find(re: Regex&, text: u8[:]) -> i64, i64 {
    let e = find_end(re, text, 0);
    if e < 0 { return -1, -1; }
    return find_start(re, text, 0, e), e;
}

// Whether text holds a match, as the crate's is_match: the reverse DFA,
// which finds where a match starts, is not run.
fn matches(re: Regex&, text: u8[:]) -> bool { find_end(re, text, 0) >= 0 }

// F(start, end) for every match, left to right, as the regex crate's
// find_iter yields them: no two overlap, and no empty match comes where the
// previous match ended.
fn each_match<F>(re: Regex&, text: u8[:]) {
    var at = 0;
    var last_end = -1;
    while at <= text.len {
        var e = find_end(re, text, at);
        if e < 0 { break; }
        var s = find_start(re, text, at, e);
        if s == e && e == last_end {
            if at == text.len { break; }
            e = find_end(re, text, at + 1);
            if e < 0 { break; }
            s = find_start(re, text, at + 1, e);
        }
        F(s, e);
        at = e;
        last_end = e;
    }
}

// The number of matches: what find_iter(text).count() counts. A match that
// cannot be empty is counted from its end alone, as the crate's count()
// does: only a match's start takes the reverse DFA.
fn count(re: Regex&, text: u8[:]) -> i64 {
    var n = 0;
    if re.nullable {
        each_match(re, text) { s, e => n++; };
        return n;
    }
    var at = 0;
    loop {
        let e = find_end(re, text, at);
        if e < 0 { break; }
        n++;
        at = e;
    }
    return n;
}

// --- capture groups --------------------------------------------------------------------

// The capture groups of a match: group k spans slots[2k]..slots[2k + 1] of
// the text, or both are -1 if it took no part in the match. Group 0 is the
// match, and the others are numbered by their opening parentheses.
struct Captures { text: const u8[:], slots: const i64[:] }

// Group k's text; empty if the group took no part in the match.
fn group(c: Captures, k: i64) -> const u8[:] {
    let s = c.slots[2 * k];
    if s < 0 { return c.text[0..0]; }
    return c.text[s..c.slots[2 * k + 1]];
}

// A step of the backtracking search: a thread to explore, or a capture slot
// to restore when the search backs out of the thread that set it.
enum Frame { Explore { pc: i32, at: i64 }, Restore { slot: i32, old: i64 } }

// The capture slots of the leftmost-first match [start, end), by
// backtracking over the program from `start` in priority order: the first
// thread to reach the match instruction is the one the match took. Each
// (instruction, position) pair is explored once at most, which `visited`,
// the caller's scratch, records.
fn backtrack(re: Regex&, text: u8[:], start: i64, end: i64, slots: i64[:], visited: bool[>..]&) {
    let prog = re.prog;
    let sets = re.sets;
    let width = end - start + 1;
    let need = prog.len * width;
    if visited.len < need { visited.resize(need, false); }
    fill(visited[..need], false);
    var stack: Frame[>..<] = [];
    fill(slots, -1);
    stack.push(Frame.Explore { pc: re.entry, at: start });
    while stack.len > 0 {
        match stack.pop() {
            Restore r => { slots[r.slot] = r.old; },
            Explore x => {
                var pc = x.pc;
                var i = x.at;
                loop {
                    let k = pc * width + (i - start);
                    if visited[k] { break; }
                    visited[k] = true;
                    match prog[pc] {
                        Byte b => {
                            guard i < end && sets[b.set][text[i]] else { break; }
                            pc = b.next;
                            i++;
                        },
                        Split sp => {
                            stack.push(Frame.Explore { pc: sp.second, at: i });
                            pc = sp.first;
                        },
                        Save sv => {
                            stack.push(Frame.Restore { slot: sv.slot, old: slots[sv.slot] });
                            slots[sv.slot] = i;
                            pc = sv.next;
                        },
                        Match => { return; },
                    }
                }
            },
        }
    }
}

// The capture slots of the match [start, end): from the groups' places
// where every group has a fixed one, and by backtracking where not.
fn captures(re: Regex&, text: u8[:], start: i64, end: i64, slots: i64[:], visited: bool[>..]&) {
    guard re.placed else { backtrack(re, text, start, end, slots, visited); return; }
    for &p, k in re.places {
        slots[2 * k] = if p.start_back { end - p.start } else { start + p.start };
        slots[2 * k + 1] = if p.end_back { end - p.end } else { start + p.end };
    }
}

// F(captures) for every match each_match finds, as the crate's
// captures_iter yields them. The slots are reused from match to match.
fn each_captures<F>(re: Regex&, text: u8[:]) {
    var slots: i64[>..] = [];
    slots.resize(2 * re.groups, -1);
    var visited: bool[>..] = [];
    each_match(re, text) { s, e =>
        captures(re, text, s, e, slots, visited);
        F(Captures { text: text, slots: slots });
    };
}

// Appends text to out with every match replaced by F(captures), as the
// crate's replace_all with a closure: the text between matches stays as it
// is.
fn format_replaced<F>(out: u8[>..]&, re: Regex&, text: u8[:]) {
    var last = 0;
    each_captures(re, text) { caps =>
        out.append(text[last..caps.slots[0]]);
        out.append(F(caps));
        last = caps.slots[1];
    };
    out.append(text[last..]);
}
)GOOSE11";
static constexpr char stdlib_12[]=R"GOOSE12(// First-fit runs with coalescing and stable backing storage. Freeing marks a
// run reusable; existing views remain valid and can observe replacement values.
// Elements must be fixed-size and hold no linear values.
// alloc_slice/realloc_slice require defaults; realloc_slice/alloc_copy require
// normally copyable values.
// Treat nodes/tree as bookkeeping and do not shrink or replace items directly.

import slice_pool_internal;

root struct slice_pool<T> {
    items: T[>..]                       = [],
    nodes: slice_pool_detail::node[>..] = [],
    tree:  slice_pool_detail::tree      = slice_pool_detail::tree { .. },
}
inline fn slice_pool_detail::defaults<T>(p: slice_pool<T>&, first: i64, end: i64) {
    let used_end = if end < p.items.len { end } else { p.items.len };
    let reused = p.items[first..used_end];
    for i in reused.len { reused[i] .= default<T>(); }
    for i in p.items.len..end { p.items.push(default<T>()); }
}

// Copy before defaulting, with memmove ordering even when a freed prefix lets
// the new run overlap the old one. New array elements are always initialized.
fn slice_pool_detail::finish<T>(p: slice_pool<T>&, idx: i64, n: i64, old_idx: i64, old: T[:]) -> T[:] {
    if idx < 0 || idx > p.items.len { abort("slice_pool.realloc_slice: span tree is corrupt"); }
    let end = p.items.check_length(idx + n, "slice_pool.realloc_slice: pool would outgrow its data stack");
    if old.len != 0 && idx != old_idx {
        let available = p.items.len - idx;
        var existing = old.len;
        if existing > available { existing = available; }
        // The destination tail is past all source elements, so it can be
        // appended before moving the overlapping existing prefix backward.
        p.items.append(old[existing..]);
        p.items[idx..idx + existing].move_from(old[..existing]);
    }
    slice_pool_detail::defaults(p, idx + old.len, end);
    return p.items[idx..end];
}

inline fn alloc_slice<T>(p: slice_pool<T>&, n: i64) -> T[:] {
    const assert !holds_linear<T>, "slice_pool.alloc_slice: a run of elements that hold linear values is not supported: keep them in a slot_pool, one handle each";
    let count = p.items.check_length(n, "slice_pool.alloc_slice: invalid slice length");
    let idx = if count == 0 || p.nodes.len == 0 { p.items.len } else { slice_pool_detail::place(p.nodes, p.tree, p.items.len, count) };
    if idx < 0 || idx > p.items.len { abort("slice_pool.alloc_slice: span tree is corrupt"); }
    let end = p.items.check_length(idx + count, "slice_pool.alloc_slice: pool would outgrow its data stack");
    slice_pool_detail::defaults(p, idx, end);
    return p.items[idx..end];
}
fn free_slice<T>(p: slice_pool<T>&, s: T[:]) {
    const assert !holds_linear<T>, "slice_pool.free_slice: a run of elements that hold linear values is not supported: keep them in a slot_pool, one handle each";
    let idx = p.items.range_index(s, "slice_pool.free_slice: slice is not from this pool");
    slice_pool_detail::release_run(p.nodes, p.tree, idx, s.len);
}

// Initialize directly from source values, including overlapping views of items.
inline fn alloc_copy<T>(p: slice_pool<T>&, src: T[:]) -> T[:] {
    const assert !holds_linear<T>, "slice_pool.alloc_copy: a run of elements that hold linear values is not supported: keep them in a slot_pool, one handle each";
    let count = p.items.check_length(src.len, "slice_pool.alloc_copy: invalid slice length");
    let idx = if count == 0 || p.nodes.len == 0 { p.items.len } else { slice_pool_detail::place(p.nodes, p.tree, p.items.len, count) };
    if idx < 0 || idx > p.items.len { abort("slice_pool.alloc_copy: span tree is corrupt"); }
    let end = p.items.check_length(idx + count, "slice_pool.alloc_copy: pool would outgrow its data stack");
    let available = p.items.len - idx;
    let existing = if count < available { count } else { available };
    // Append beyond all source elements before overwriting a shared prefix.
    if existing < count { p.items.append(src[existing..]); }
    if existing != 0 { p.items[idx..idx + existing].move_from(src[..existing]); }
    return p.items[idx..end];
}
fn realloc_slice<T>(p: slice_pool<T>&, s: T[:], n: i64) -> T[:] {
    const assert !holds_linear<T>, "slice_pool.realloc_slice: a run of elements that hold linear values is not supported: keep them in a slot_pool, one handle each";
    let count = p.items.check_length(n, "slice_pool.realloc_slice: invalid slice length");
    let idx = p.items.range_index(s, "slice_pool.realloc_slice: slice is not from this pool");
    if count <= s.len {
        slice_pool_detail::release_run(p.nodes, p.tree, idx + count, s.len - count);
        return p.items[idx..idx + count];
    }
    var to = idx;
    if s.len == 0 { to = slice_pool_detail::place(p.nodes, p.tree, p.items.len, count); }
    else if idx + s.len != p.items.len { to = slice_pool_detail::regrow(p.nodes, p.tree, p.items.len, idx, s.len, count); }
    return slice_pool_detail::finish(p, to, count, idx, s);
}

// Linear runs (docs/design/ownership.md): take_slice and take_copy give a
// run as a `linear T[:]`, a claim the checker holds its holder to passing to
// release exactly once, or to resize, which gives back the run that
// replaces it. Anything else borrows the run as the T[:] it is. An empty
// run holds nothing, and releasing one is harmless.
trusted fn take_slice<T>(p: slice_pool<T>&, n: i64) -> linear T[:] {
    return alloc_slice(p, n);
}

trusted fn take_copy<T>(p: slice_pool<T>&, src: T[:]) -> linear T[:] {
    return alloc_copy(p, src);
}

trusted fn release<T>(p: slice_pool<T>&, s: linear T[:]) {
    free_slice(p, s);
}

trusted fn resize<T>(p: slice_pool<T>&, s: linear T[:], n: i64) -> linear T[:] {
    return realloc_slice(p, s, n);
}

// Retain values and backing storage; every element belongs to one free run.
fn recycle_all<T>(p: slice_pool<T>&) {
    const assert !holds_linear<T>, "slice_pool.recycle_all: a run of elements that hold linear values is not supported: keep them in a slot_pool, one handle each";
    if p.nodes.len == 0 && p.items.len == 0 { return; }
    while p.nodes.len < 2 { p.nodes.push(slice_pool_detail::node { .. }); }
    p.tree = slice_pool_detail::tree { root: 1, height: 0, chain: 0 };
    p.nodes[1] = slice_pool_detail::node { .. };
    if p.items.len != 0 {
        p.nodes[1].n = 1;
        p.nodes[1].data[31] = p.items.len;
    }
    for i in 2..p.nodes.len {
        p.nodes[i].n = 0;
        p.nodes[i].link = p.tree.chain;
        p.tree.chain = i;
    }
}

// Return the memory of every free run to the OS, as os::trim_memory does for
// stack tops: the complete pages inside each free span are discarded and read
// back as zeros, the value alloc_slice gives them anyway. Live runs, views,
// items.len and the address space are kept; an allocation that reuses a span
// takes its pages again. u8 pools only for now, whose all-zero bytes are a
// valid value. False means an OS request failed.
fn trim(p: slice_pool<u8>&) -> bool {
    if p.nodes.len == 0 { return true; }
    return slice_pool_detail::trim_pages(p.nodes, p.tree, p.items[..], 1);
}
)GOOSE12";
static constexpr char stdlib_13[]=R"GOOSE13(namespace slice_pool_detail;

// A 512-byte B+ node: leaves use 31 keys and 31 counts; inner nodes use
// 20 keys, 20 subtree maxima and 20 child indices in the same typed storage.
// Node 0 stays zero and terminates the chain of emptied nodes.
struct node { n: i64, link: i64, data: i64[62] }
struct tree { root: i64, height: i64, chain: i64 }

// The runtime's span tree, reusable[]'s, in a copy (gs_spc_*) with tree as its
// header. It checks every node number and count it reads from nodes and tree,
// which the program can write, and aborts on one that is wrong.
extern fn place(nodes: node[>..]&, tree: tree&, length: i64, cnt: i64) -> i64 = "gs_slice_pool_place";
extern fn release_run(nodes: node[>..]&, tree: tree&, idx: i64, cnt: i64) = "gs_slice_pool_free";
extern fn regrow(nodes: node[>..]&, tree: tree&, length: i64, idx: i64, old: i64,
                 cnt: i64) -> i64 = "gs_slice_pool_regrow";
// Discards the complete pages inside every free span of items (elements of
// elem bytes); false means an OS request failed.
extern fn trim_pages(nodes: node[>..]&, tree: tree&, items: u8[:], elem: i64) -> bool = "gs_slice_pool_trim";
)GOOSE13";
static constexpr char stdlib_14[]=R"GOOSE14(// Fixed-size values with stable slots and a LIFO freelist.
// A free marks a slot reusable; it does not destroy or remove its value.
// References remain valid and observe the replacement when that slot is reused.
// Like reusable, double frees are logical errors, not tracked occupancy checks.
// Treat free_slots as bookkeeping and do not shrink or replace items directly.
root struct slot_pool<T> {
    items:      T[>..]    = [],
    free_slots: i64[>..<] = [],
}

// The index and reference operations are for elements that hold no linear
// values: a slot they free is reused as it is, with whatever its element
// still held.
fn alloc_index<T>(pool: slot_pool<T>&, value: T) -> i64 {
    const assert !holds_linear<T>, "slot_pool.alloc_index: an element that holds linear values is allocated with take, whose handle release takes back";
    if pool.free_slots.len != 0 {
        let i = pool.free_slots.pop();
        pool.items[i] .= value;
        return i;
    }
    let i = pool.items.len;
    pool.items.push(value);
    return i;
}

fn alloc_ref<T>(pool: slot_pool<T>&, value: T) -> T& {
    const assert !holds_linear<T>, "slot_pool.alloc_ref: an element that holds linear values is allocated with take, whose handle release takes back";
    if pool.free_slots.len != 0 {
        let i = pool.free_slots.pop();
        pool.items[i] .= value;
        return pool.items[i];
    }
    return pool.items.push(value);
}

// Select the destination before calling F, then construct its result there.
// This supports relative links whose offsets depend on the receiving slot.
fn alloc_with<T, F>(pool: slot_pool<T>&) -> T& {
    const assert !holds_linear<T>, "slot_pool.alloc_with: an element that holds linear values is allocated with take_with, whose handle release takes back";
    if pool.free_slots.len != 0 {
        let i = pool.free_slots.pop();
        pool.items[i] .= F();
        return pool.items[i];
    }
    return pool.items.push(F());
}

fn alloc_index_with<T, F>(pool: slot_pool<T>&) -> i64 {
    const assert !holds_linear<T>, "slot_pool.alloc_index_with: an element that holds linear values is allocated with take_with, whose handle release takes back";
    if pool.free_slots.len != 0 {
        let i = pool.free_slots.pop();
        pool.items[i] .= F();
        return i;
    }
    pool.items.push(F());
    return pool.items.len - 1;
}

fn free<T>(pool: slot_pool<T>&, i: i64) {
    const assert !holds_linear<T>, "slot_pool.free: an element that holds linear values is given up with release, whose block consumes what it holds";
    if i < 0 || i >= pool.items.len { abort("slot_pool.free: index is not a slot of this pool"); }
    pool.free_slots.push(i);
}

fn free_ref<T>(pool: slot_pool<T>&, value: T&) {
    const assert !holds_linear<T>, "slot_pool.free_ref: an element that holds linear values is given up with release, whose block consumes what it holds";
    free(pool, pool.items.index_of(value));
}

// Retain storage and values, but make every slot available again, in index
// order. Existing references observe replacements just as with individual frees.
fn recycle_all<T>(pool: slot_pool<T>&) {
    const assert !holds_linear<T>, "slot_pool.recycle_all: elements that hold linear values are given up with release_all, whose block consumes what each holds";
    pool.free_slots.clear();
    var i = pool.items.len;
    while i > 0 { i--; pool.free_slots.push(i); }
}

// Linear handles (docs/design/ownership.md). take gives a slot as a
// `linear T&`, a claim the checker holds its holder to passing to release
// exactly once; anything else borrows the handle as the T& it is. The
// index and reference operations above stay beside these for elements that
// hold no linear values, unchecked: the rule covers a pool as far as its
// slots are taken and released through these. A slot of elements that hold
// linear values is reused by take only after release emptied it.
trusted fn take<T>(pool: slot_pool<T>&, value: T) -> linear T& {
    if pool.free_slots.len != 0 {
        let i = pool.free_slots.pop();
        pool.items[i] .= value;
        return pool.items[i];
    }
    return pool.items.push(value);
}

// As alloc_with: F builds the value in the slot take chose.
trusted fn take_with<T, F>(pool: slot_pool<T>&) -> linear T& {
    if pool.free_slots.len != 0 {
        let i = pool.free_slots.pop();
        pool.items[i] .= F();
        return pool.items[i];
    }
    return pool.items.push(F());
}

// What free does, for the release of any element: one that holds linear values
// has been emptied by then.
fn slot_pool_detail::free_slot<T>(pool: slot_pool<T>&, i: i64) {
    if i < 0 || i >= pool.items.len { abort("slot_pool.free: index is not a slot of this pool"); }
    pool.free_slots.push(i);
}

// Ends the claim of h and makes its slot available again. A T holding linear
// values of its own takes the form with a block, which is given the
// element and must take() every linear field of it: the checker refuses a
// release that leaves one.
// A handle kept in a field and taken out again is no longer provably this
// pool's to the checker, which the release then checks as it runs.
trusted fn release<T>(pool: slot_pool<T>&, h: linear T&) {
    slot_pool_detail::free_slot(pool, pool.items.index_of(h, "slot_pool.release: handle is not a slot of this pool"));
}

trusted fn release<T, F>(pool: slot_pool<T>&, h: linear T&) {
    F(h);
    slot_pool_detail::free_slot(pool, pool.items.index_of(h, "slot_pool.release: handle is not a slot of this pool"));
}

// Empties the pool: F is given every element, moved out, live or free, to
// consume what it holds, a released one holding nothing. A local pool whose
// elements hold linear values must end this way, and no handle into the pool
// may be used after it.
fn release_all<T, F>(pool: slot_pool<T>&) {
    while pool.items.len > 0 { F(pool.items.pop()); }
    pool.free_slots.clear();
}
)GOOSE14";
static constexpr char stdlib_15[]=R"GOOSE15(// The Goose standard library: `std` (docs/stdlib.md; the design is
// docs/design/stdlib_design.md).
// Functions over the language's own types; nothing here allocates, and
// nothing non-fixed is ever taken by value (spec §4.1). Fresh arrays come
// back as T[>..] and land in the caller's destination (§7.3); "maybe an
// element" is a T? into the input; positions are i64 with -1 for none.

// ---- scalars and bits --------------------------------------------------

fn min<T>(a: T, b: T) -> T { if b < a { return b; } return a; }
fn max<T>(a: T, b: T) -> T { if a < b { return b; } return a; }
fn clamp<T>(x: T, lo: T, hi: T) -> T {
    if x < lo { return lo; }
    if hi < x { return hi; }
    return x;
}

fn abs<T>(x: T) -> T { if x < 0 { return -x; } return x; }
// libm's, which clear the sign bit: abs(-0.0) is 0.0, as IEEE 754 has it.
extern fn abs(x: f32) -> f32 = "fabsf";
extern fn abs(x: f64) -> f64 = "fabs";

// Truncating remainder pairs with `/`. The product stays between a and
// zero; divisor -1 has remainder zero even when its quotient cannot fit.
fn rem<T>(a: T, b: T) -> T {
    // A negative all-ones divisor is -1; this also accepts unsigned types.
    if b < 0 && ~b == 0 { return 0; }
    return a - (a / b) * b;
}

// Euclidean division pairs with `%`. Adjust the truncating quotient from
// its remainder, without forming a - (a % b), which can underflow.
fn div_euclid<T>(a: T, b: T) -> T {
    let q = a / b;
    if rem(a, b) < 0 {
        if b > 0 { return q - 1; }
        return q + 1;
    }
    return q;
}

fn sign<T>(x: T) -> T {
    if x < 0 { return -1; }
    if 0 < x { return 1; }
    return 0;
}
fn sign(x: f32) -> f32 {
    if x < 0.0 { return -1.0; }
    if 0.0 < x { return 1.0; }
    return 0.0;
}
fn sign(x: f64) -> f64 {
    if x < 0.0 { return -1.0; }
    if 0.0 < x { return 1.0; }
    return 0.0;
}

// a + (b - a) * t, as HLSL does. When b - a overflows although a and b are
// finite, the result is not finite.
fn lerp(a: f32, b: f32, t: f32) -> f32 { a + (b - a) * t }
fn lerp(a: f64, b: f64, t: f64) -> f64 { a + (b - a) * t }

// The smallest power of two that is at least max(x, 1), aborting past 2^62.
fn next_pow2(x: i64) -> i64 {
    if x <= 1 { return 1; }
    assert(x <= 1 << 62);
    var v = (x - 1) as! u64;
    v |= v >> 1; v |= v >> 2; v |= v >> 4; v |= v >> 8; v |= v >> 16; v |= v >> 32;
    return (v + 1) as! i64;
}

// The bits set, and the leading / trailing zero bits, 64 for zero: the
// runtime's (src/runtime/runtime_ext.h), one instruction where it can.
extern fn popcount(x: u64) -> i64 = "gs_popcount";
extern fn clz(x: u64) -> i64 = "gs_clz";
extern fn ctz(x: u64) -> i64 = "gs_ctz";

// a * b in 128 bits: mul_hi is the high half (the runtime's, one
// instruction where the C compiler has one), and mul_wide both halves from
// one multiplication. Multi-precision arithmetic multiplies 64-bit limbs
// with it.
extern fn mul_hi(a: u64, b: u64) -> u64 = "gs_mul_hi";
extern fn bits_detail::mul_wide(a: u64, b: u64, lo: u64&) -> u64 = "gs_mul_wide";
fn mul_wide(a: u64, b: u64) -> u64, u64 {
    var lo: u64 = 0;
    let hi = bits_detail::mul_wide(a, b, lo);
    return hi, lo;
}

// a + b + c with its carry out, and a - b - c with its borrow out, where
// any nonzero carry or borrow c in counts as 1: the chains of
// multi-precision addition and subtraction. Sum and carry are one call to
// the runtime, so that the C compiler sees one addition with carry (adc,
// adcs; no branch).
extern fn bits_detail::add_carry(a: u64, b: u64, c: u64, k: u64&) -> u64 = "gs_add_carry";
extern fn bits_detail::sub_borrow(a: u64, b: u64, c: u64, k: u64&) -> u64 = "gs_sub_borrow";
fn add_carry(a: u64, b: u64, c: u64) -> u64, u64 {
    var k: u64 = 0;
    let s = bits_detail::add_carry(a, b, c, k);
    return s, k;
}
fn sub_borrow(a: u64, b: u64, c: u64) -> u64, u64 {
    var k: u64 = 0;
    let d = bits_detail::sub_borrow(a, b, c, k);
    return d, k;
}

// x's bits rotated by n, an integer of any type taken modulo the width: a
// negative n turns the other way. Masking n first makes its conversion to
// i64 exact at every count type. These and byte_swap are the runtime's, so
// that each is one instruction where the C compiler has one.
extern fn bits_detail::rotl32(x: u32, n: i64) -> u32 = "gs_rotl32";
extern fn bits_detail::rotl64(x: u64, n: i64) -> u64 = "gs_rotl64";
extern fn bits_detail::rotr32(x: u32, n: i64) -> u32 = "gs_rotr32";
extern fn bits_detail::rotr64(x: u64, n: i64) -> u64 = "gs_rotr64";
fn rotl<N>(x: u32, n: N) -> u32 { bits_detail::rotl32(x, (n & 31) as i64) }
fn rotl<N>(x: u64, n: N) -> u64 { bits_detail::rotl64(x, (n & 63) as i64) }
fn rotr<N>(x: u32, n: N) -> u32 { bits_detail::rotr32(x, (n & 31) as i64) }
fn rotr<N>(x: u64, n: N) -> u64 { bits_detail::rotr64(x, (n & 63) as i64) }

// x with its bytes in the opposite order.
extern fn bits_detail::byte_swap16(x: u16) -> u16 = "gs_byte_swap16";
extern fn bits_detail::byte_swap32(x: u32) -> u32 = "gs_byte_swap32";
extern fn bits_detail::byte_swap64(x: u64) -> u64 = "gs_byte_swap64";
fn byte_swap(x: u16) -> u16 { bits_detail::byte_swap16(x) }
fn byte_swap(x: u32) -> u32 { bits_detail::byte_swap32(x) }
fn byte_swap(x: u64) -> u64 { bits_detail::byte_swap64(x) }

// Integers of any type. ilog2 is floor(log2(x)), -1 where there is none
// (x <= 0); isqrt is floor(sqrt(x)) and aborts on a negative x.
fn is_pow2<T>(x: T) -> bool { x > 0 && (x & (x - 1)) == 0 }
fn ilog2<T>(x: T) -> i64 {
    if x <= 0 { return -1; }
    return 63 - clz(x as! u64);
}
fn isqrt<T>(x: T) -> T {
    assert(x >= 0);
    let v = x as! u64;
    if v < 2 { return x; }
    // Newton's steps from a power of two above the root fall to its floor.
    var r: u64 = 1 << ((63 - clz(v)) / 2 + 1);
    loop {
        let next = (r + v / r) >> 1;
        if next >= r { return r as! T; }
        r = next;
    }
}

// The greatest common divisor and least common multiple, never negative:
// gcd(0, 0) == 0 and lcm(x, 0) == 0. They work on the magnitudes as u64,
// so MIN is no special case, and assert that the result fits in T
// (gcd(MIN, 0) and an lcm past MAX do not), as no wrapped value is either
// one.
fn gcd<T>(a: T, b: T) -> T { gcd_fit<T>(gcd_u64(gcd_magnitude(a), gcd_magnitude(b))) }
fn lcm<T>(a: T, b: T) -> T {
    let x = gcd_magnitude(a);
    let y = gcd_magnitude(b);
    if x == 0 || y == 0 { return 0; }
    let q = x / gcd_u64(x, y);
    assert(q <= 0xFFFFFFFFFFFFFFFF / y);
    return gcd_fit<T>(q * y);
}
fn gcd_magnitude<T>(x: T) -> u64 {
    if x < 0 { return 0 - (x as! u64); }
    return x as! u64;
}
fn gcd_fit<T>(r: u64) -> T {
    let t = r as! T;
    assert(t >= 0 && t as! u64 == r);
    return t;
}
// Stein's binary algorithm: shifts and subtractions in place of division.
fn gcd_u64(a: u64, b: u64) -> u64 {
    if a == 0 || b == 0 { return a | b; }
    let shift = ctz(a | b);
    var x = a >> ctz(a);
    var y = b;
    loop {
        y = y >> ctz(y);
        if x > y { swap(x, y); }
        y -= x;
        if y == 0 { return x << shift; }
    }
}

// The values a and b refer to. `T&` of a reference type is that reference
// (spec §3.8), so for two elements of an array of references this swaps
// what they point to; swap_at swaps the elements themselves.
fn swap<T>(a: T&, b: T&) {
    let t = a;
    a = b;
    b = t;
}

// ---- hashing -------------------------------------------------------------
// One overload per scalar type: a u8 widens equally well into i64 and u64,
// so a single generic would be ambiguous. Integers get a multiply-xorshift
// mix (the low bits are what `dictionary` masks and keeps as slot tags). A
// negative integer mixes as its two's-complement bits (`as!`, since that
// conversion changes the value on purpose), and a float as its bits, with
// their high half folded into the low half first: a double's low bits are
// often zero (52 of them for 1.0), and the multiply carries bits only
// upwards. The fold and the mix are invertible, so distinct floats hash
// apart.

fn hash_mix(x: u64) -> u64 {
    var h = x * 11400714819323198485;
    h = h ^ (h >> 32);
    return h;
}

fn hash(x: i8) -> u64 { hash_mix(x as! u64) }
fn hash(x: i16) -> u64 { hash_mix(x as! u64) }
fn hash(x: i32) -> u64 { hash_mix(x as! u64) }
fn hash(x: i64) -> u64 { hash_mix(x as! u64) }
fn hash(x: u8) -> u64 { hash_mix(x) }
fn hash(x: u16) -> u64 { hash_mix(x) }
fn hash(x: u32) -> u64 { hash_mix(x) }
fn hash(x: u64) -> u64 { hash_mix(x) }
fn hash(x: bool) -> u64 { if x { return hash_mix(1); } return hash_mix(2); }
// -0.0 hashes as 0.0, which it equals; an f32 as the f64 of its value.
fn hash(x: f32) -> u64 { hash(x as f64) }
fn hash(x: f64) -> u64 {
    if x == 0.0 { return hash_mix(0); }
    let b = float_text::bits_of(x);
    return hash_mix(b ^ (b >> 32));
}

// The 8 bytes of s from i, and the 4 bytes, little-endian; C compilers turn
// each into one load.
fn hash_le64(s: u8[:], i: i64) -> u64 {
    let c = s[i..i + 8];
    c[0] | (c[1] as u64) << 8 | (c[2] as u64) << 16 | (c[3] as u64) << 24 |
        (c[4] as u64) << 32 | (c[5] as u64) << 40 | (c[6] as u64) << 48 | (c[7] as u64) << 56
}
fn hash_le32(s: u8[:], i: i64) -> u64 {
    let c = s[i..i + 4];
    c[0] | (c[1] as u64) << 8 | (c[2] as u64) << 16 | (c[3] as u64) << 24
}

// Bytes, 8 at a time: one multiply and a rotate per word but the last,
// which is the final 8 bytes (overlapping the words before) or, for a short
// s, its bytes gathered into one word, and the length is the seed. The last
// word goes through two multiply-xorshift rounds, after which every input bit
// reaches the low bits. Keys longer than 24 bytes take hash_lanes, a call of
// its own from this early return, so that the short keys' code stays small
// enough for the C compiler to inline into a dictionary's lookups.
fn hash(s: u8[:]) -> u64 {
    let n = s.len;
    if n > 24 { return hash_lanes(s); }
    var h = (n as! u64) * 11400714819323198485;
    var w: u64 = 0;
    if n > 8 {
        var i = 0;
        while i < n - 8 {
            h = (h ^ hash_le64(s, i)) * 11400714819323198485;
            h = rotl(h, 29);
            i += 8;
        }
        w = hash_le64(s, n - 8);
    } else if n >= 4 {
        w = hash_le32(s, 0) | hash_le32(s, n - 4) << 32;
    } else if n > 0 {
        w = s[0] | (s[n >> 1] as u64) << 8 | (s[n - 1] as u64) << 16;
    }
    h = (h ^ w) * 11400714819323198485;
    h = (h ^ (h >> 32)) * 15485907386658061715;
    return h ^ (h >> 32);
}

// hash of an s longer than 24 bytes. Each word's round waits for the one
// before, so the words before the last 24 bytes or fewer go to two lanes of
// rounds, the even and the odd words of each 16 bytes, which a processor
// overlaps; the second is folded into the first for the remaining words.
fn hash_lanes(s: u8[:]) -> u64 {
    let n = s.len;
    var h = (n as! u64) * 11400714819323198485;
    var g = h ^ 0x9E3779B97F4A7C15;
    var i = 0;
    while i < n - 24 {
        h = (h ^ hash_le64(s, i)) * 11400714819323198485;
        h = rotl(h, 29);
        g = (g ^ hash_le64(s, i + 8)) * 11400714819323198485;
        g = rotl(g, 29);
        i += 16;
    }
    h = h ^ rotl(g, 31);
    while i < n - 8 {
        h = (h ^ hash_le64(s, i)) * 11400714819323198485;
        h = rotl(h, 29);
        i += 8;
    }
    h = (h ^ hash_le64(s, n - 8)) * 11400714819323198485;
    h = (h ^ (h >> 32)) * 15485907386658061715;
    return h ^ (h >> 32);
}

fn hash_combine(seed: u64, h: u64) -> u64 {
    seed ^ (h + 11400714819323198485 + (seed << 6) + (seed >> 2))
}

// ---- random numbers ---------------------------------------------------------
// splitmix64: one word of state, which is also the seed.

struct rng { s: u64 }

fn rand_u64(r: rng&) -> u64 {
    r.s = r.s + 11400714819323198485;
    var z = r.s;
    z = (z ^ (z >> 30)) * 13787848793156543929;
    z = (z ^ (z >> 27)) * 10723151780598845931;
    return z ^ (z >> 31);
}

// Uniform in [0, n), n > 0. x % n alone favors the low results wherever n
// does not divide 2^64; x is drawn again while it is below 2^64 % n, which
// leaves an equal count of each result. That bound is under n, so it is
// worked out only for an x below n, and every x kept gives x % n, as before.
fn rand_int(r: rng&, n: i64) -> i64 {
    assert(n > 0);
    let m = n as u64;
    var x = rand_u64(r);
    if x < m {
        let t = (~m + 1) % m;   // 2^64 % m
        while x < t { x = rand_u64(r); }
    }
    return (x % m) as i64;
}

// Uniform in [0, size), or [lo, lo + size), size > 0; the range has to fit
// in i64. A size, not an end, so a range is never empty by an off-by-one.
fn rand_range(r: rng&, size: i64) -> i64 { rand_int(r, size) }
fn rand_range(r: rng&, lo: i64, size: i64) -> i64 {
    assert(size > 0);
    return lo + rand_int(r, size);
}

// Uniform in [0, 1): the top 53 (24) bits, scaled by 2^-53 (2^-24), so every
// result is a multiple of that step and each is equally likely.
fn rand_flt(r: rng&) -> f64 { (rand_u64(r) >> 11) * (1.0 / 9007199254740992.0) }
fn rand_f32(r: rng&) -> f32 { (rand_u64(r) >> 40) * (1.0 / 16777216.0) }

// std imports nothing, so it names the two libm functions rand_gaussian needs
// itself, in a namespace of their own, apart from math's sqrt and log.
extern fn rand_detail::sqrt(x: f64) -> f64 = "gs_sqrt";
extern fn rand_detail::log(x: f64) -> f64 = "gs_log";

// Gaussian: the standard normal distribution (mean 0, variance 1), by
// Marsaglia's polar method. A point
// drawn uniformly in the square is kept once it lands inside the unit circle
// (about 79% of tries), and gives two independent draws. rng holds only
// its seed, so the second is dropped, and a seed always gives the same
// draws. Those are the same everywhere that libm's log agrees.
fn rand_gaussian(r: rng&) -> f64 {
    loop {
        let u = 2.0 * rand_flt(r) - 1.0;
        let v = 2.0 * rand_flt(r) - 1.0;
        let s = u * u + v * v;
        if s > 0.0 && s < 1.0 {
            return u * rand_detail::sqrt(-2.0 * rand_detail::log(s) / s);
        }
    }
}

// Fisher-Yates.
// The functions that move elements around store whole elements with `.=`,
// which moves a reference element itself rather than writing through it
// (spec §3.8), and hold one in a `T` local, which keeps a reference: the
// plain one, for relative elements, which the store back encodes (§3.9).
fn shuffle<T>(xs: T[:], r: rng&) {
    var i = xs.len - 1;
    while i > 0 {
        let j = rand_int(r, i + 1);
        let t: T = xs[i];
        xs[i] .= xs[j];
        xs[j] .= t;
        i -= 1;
    }
}

// ---- arrays: reading and searching -------------------------------------------

fn swap_at<T>(xs: T[:], i: i64, j: i64) {
    let t: T = xs[i];
    xs[i] .= xs[j];
    xs[j] .= t;
}

// F(x), last to first.
fn each_rev<T, F>(xs: T[:]) {
    var i = xs.len;
    while i > 0 {
        i -= 1;
        F(xs[i]);
    }
}

// F(chunk, i) over consecutive slices of n elements; the last may be short.
fn each_chunk<T, F>(xs: T[:], n: i64) {
    assert(n > 0);
    var i = 0;
    var k = 0;
    while i < xs.len {
        let e = min(i + n, xs.len);
        F(xs[i..e], k);
        i = e;
        k += 1;
    }
}

// The first x with F(x), as a reference into xs; null if none.
fn find<T, F>(xs: T[:]) -> T? {
    for &x in xs { if F(x) { return x; } }
    return null;
}

fn find_index<T, F>(xs: T[:]) -> i64 {
    for x, i in xs { if F(x) { return i; } }
    return -1;
}

// The first i with xs[i] == v, -1 if none. (`index_of` is the builtin that
// turns an element reference into its index.)
fn position<T>(xs: T[:], v: T) -> i64 {
    for x, i in xs { if x == v { return i; } }
    return -1;
}

// any rather than position(xs, v) >= 0, which would pass v on by value: a
// non-fixed v, such as a string, is never copied implicitly (§4.1).
fn contains<T>(xs: T[:], v: T) -> bool { any(xs) { it == v } }

fn any<T, F>(xs: T[:]) -> bool {
    for x in xs { if F(x) { return true; } }
    return false;
}

fn all<T, F>(xs: T[:]) -> bool {
    for x in xs { if !F(x) { return false; } }
    return true;
}

fn count<T, F>(xs: T[:]) -> i64 {
    var n = 0;
    for x in xs { if F(x) { n += 1; } }
    return n;
}

fn min<T>(xs: T[:]) -> T {
    assert(xs.len > 0);
    var m = xs[0];
    for x in xs { if x < m { m = x; } }
    return m;
}
fn min<T, F>(xs: T[:]) -> T {
    assert(xs.len > 0);
    var m = xs[0];
    for x in xs { if F(x, m) { m = x; } }
    return m;
}
fn max<T>(xs: T[:]) -> T {
    assert(xs.len > 0);
    var m = xs[0];
    for x in xs { if m < x { m = x; } }
    return m;
}
fn max<T, F>(xs: T[:]) -> T {
    assert(xs.len > 0);
    var m = xs[0];
    for x in xs { if F(m, x) { m = x; } }
    return m;
}

// The index of the element with the smallest / largest key F(x); -1 if empty.
fn min_by<T, F>(xs: T[:]) -> i64 {
    if xs.len == 0 { return -1; }
    var best = 0;
    var bk = F(xs[0]);
    for x, i in xs {
        let k = F(x);
        if k < bk { bk = k; best = i; }
    }
    return best;
}
fn max_by<T, F>(xs: T[:]) -> i64 {
    if xs.len == 0 { return -1; }
    var best = 0;
    var bk = F(xs[0]);
    for x, i in xs {
        let k = F(x);
        if bk < k { bk = k; best = i; }
    }
    return best;
}

fn last<T>(xs: T[:]) -> T& {
    assert(xs.len > 0);
    xs[xs.len - 1]
}

// The first i with !F(xs[i]), where F holds on a prefix of xs.
fn lower_bound<T, F>(xs: T[:]) -> i64 {
    var lo = 0;
    var hi = xs.len;
    while lo < hi {
        let mid = lo + (hi - lo) / 2;
        if F(xs[mid]) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}

// xs sorted by < (or by F(a, b), "a goes before b"): the position of v (or
// where it would go), and whether it is there.
fn binary_search<T>(xs: T[:], v: T) -> i64, bool {
    return binary_search(xs, v) { a, b => a < b };
}
fn binary_search<T, F>(xs: T[:], v: T) -> i64, bool {
    var lo = 0;
    var hi = xs.len;
    while lo < hi {
        let mid = lo + (hi - lo) / 2;
        if F(xs[mid], v) { lo = mid + 1; } else { hi = mid; }
    }
    return lo, lo < xs.len && !F(v, xs[lo]);
}

// The first / last occurrence of a subsequence, -1 if none.
fn find<T>(xs: T[:], sub: T[:]) -> i64 {
    if sub.len == 0 { return 0; }
    var i = 0;
    while i + sub.len <= xs.len {
        if xs[i] == sub[0] && xs[i..i + sub.len] == sub { return i; }
        i += 1;
    }
    return -1;
}
fn rfind<T>(xs: T[:], sub: T[:]) -> i64 {
    if sub.len == 0 { return xs.len; }
    if sub.len > xs.len { return -1; }
    var i = xs.len - sub.len;
    while i >= 0 {
        if xs[i] == sub[0] && xs[i..i + sub.len] == sub { return i; }
        i -= 1;
    }
    return -1;
}

fn starts_with<T>(xs: T[:], p: T[:]) -> bool { p.len <= xs.len && xs[..p.len] == p }
fn ends_with<T>(xs: T[:], p: T[:]) -> bool { p.len <= xs.len && xs[xs.len - p.len..] == p }

// ---- byte sets ------------------------------------------------------------------

// A set of bytes, prepared by byte_set for find_any and find_pair, which the
// runtime runs over 16 bytes at a time where it can (gs_scan_any in
// src/runtime/runtime_impl.h, whose gs_byteset has this layout). `members`
// is the set. The rest says how a block is tested for it: kind 1 to 3 by
// comparing with that many of `bytes`, kind 4 as the range bytes[0] ..
// bytes[0] + bytes[1], kind 0 being the empty set, and with `invert` the set
// is the complement of what the kind describes. Every set also has tables,
// bit k of lo[j] standing for the byte k * 16 + j and of hi[j] for 128 + k *
// 16 + j, which are all a set of kind 5 is tested by.
struct ByteSet {
    members: bool[256],
    kind:    u8,
    invert:  bool,
    bytes:   u8[3],
    lo:      u8[16],
    hi:      u8[16],
}

fn byte_set(members: bool[256]) -> ByteSet {
    var n = 0;
    for m in members { if m { n += 1; } }
    var s = ByteSet { members: members, kind: 5, invert: false, bytes: [0; 3], lo: [0; 16],
                      hi: [0; 16] };
    for b in 256 {
        if members[b] {
            let bit = (1 << ((b >> 4) & 7)) as u8;
            if b < 128 { s.lo[b & 15] |= bit; } else { s.hi[b & 15] |= bit; }
        }
    }
    // The bytes a kind describes: the members, or the others where those
    // are fewer.
    let invert = n > 128;
    var k = 0;
    var first = 0;
    var last = 0;
    for b in 256 {
        if members[b] != invert {
            if k == 0 { first = b; }
            if k < 3 { s.bytes[k] = b as u8; }
            last = b;
            k += 1;
        }
    }
    if k <= 3 {
        s.kind = k as u8;
        s.invert = invert;
        for j in k..3 { s.bytes[j] = s.bytes[0]; }
    } else if last - first + 1 == k {
        s.kind = 4;
        s.invert = invert;
        s.bytes[0] = first as u8;
        s.bytes[1] = (last - first) as u8;
    }
    return s;
}

// The set of the bytes in `bytes`.
fn byte_set(bytes: u8[:]) -> ByteSet {
    var members: bool[256] = [false; 256];
    for b in bytes { members[b] = true; }
    return byte_set(members);
}

// The first i with s[i] in the set, -1 if none.
extern fn find_any(s: const u8[:], set: const ByteSet&) -> i64 = "gs_find_any";

// find_pair, but for its check of d.
extern fn byte_set_pair(s: const u8[:], a: const ByteSet&, d: i64,
                          b: const ByteSet&) -> i64 = "gs_find_pair";

// The first i with s[i] in a and s[i + d] in b, of those with i + d < s.len;
// -1 if none. d >= 0.
fn find_pair(s: u8[:], a: const ByteSet&, d: i64, b: const ByteSet&) -> i64 {
    assert(d >= 0);
    return byte_set_pair(s, a, d, b);
}

// ---- arrays: transforming ------------------------------------------------------

fn map<T, F>(xs: T[:]) {
    var out = [];
    for x in xs { out.push(F(x)); }
    return out;
}

fn filter<T, F>(xs: T[:]) -> T[>..] {
    var out: T[>..] = [];
    for x in xs { if F(x) { out.push(copy(x)); } }
    return out;
}

// acc = F(acc, x) for each x, from the seed.
fn fold<T, A, F>(xs: T[:], acc: A) -> A {
    var a = acc;
    for x in xs { a = F(a, x); }
    return a;
}

fn sum<T>(xs: T[:]) -> T {
    var s = default<T>();
    for x in xs { s += x; }
    return s;
}

fn concat<T>(a: T[:], b: T[:]) -> T[>..] {
    var out: T[>..] = [];
    out.append(a);
    out.append(b);
    return out;
}

// ---- arrays: in place -------------------------------------------------------------

fn fill<T>(xs: T[:], v: T) { for i in xs.len { xs[i] .= v; } }

// Element by element, first to last; the lengths must agree.
// `dst.copy_from(src)` names the direction the call takes.
fn copy_from<T>(dst: T[:], src: T[:]) {
    assert(dst.len == src.len);
    for i in dst.len { dst[i] .= src[i]; }
}

// The same copy under the old name. `dst.copy_into(src)` reads as a copy
// out of dst, so a call warns. The arguments are unchanged: destination first.
deprecated "use copy_from" fn copy_into<T>(dst: T[:], src: T[:]) {
    copy_from(dst, src);
}

fn reverse<T>(xs: T[:]) {
    var i = 0;
    var j = xs.len - 1;
    while i < j {
        swap_at(xs, i, j);
        i += 1;
        j -= 1;
    }
}

// ASCII, in place.
fn to_lower(s: u8[:]) {
    for &c in s {
        let mask: u8 = if c >= 'A' && c <= 'Z' { 32 } else { 0 };
        c |= mask;
    }
}
fn to_upper(s: u8[:]) {
    for &c in s {
        let mask: u8 = if c >= 'a' && c <= 'z' { 32 } else { 0 };
        c ^= mask;
    }
}

// ---- arrays: sorting -----------------------------------------------------------
// The sort_ helpers take the comparator as F, "a goes before b", and are
// only meant to be called from sort and stable_sort. Every index they use
// stays in range whatever F returns, so a comparator that is no strict weak
// ordering leaves some permutation of the input rather than an abort.

// Insertion sort. Stable: an element moves only past those it goes strictly
// before.
fn sort_insertion<T, F>(v: T[:]) {
    for i in 1..v.len {
        let x: T = v[i];
        var j = i;
        while j > 0 {
            let y: T = v[j - 1];
            if !F(x, y) { break; }
            v[j] .= y;
            j -= 1;
        }
        v[j] .= x;
    }
}

// The length of the run v starts with: elements in order, or in strictly
// descending order, which are reversed in place so that they are in order
// too. Reversing a strictly descending run keeps a stable sort stable.
fn sort_run<T, F>(v: T[:]) -> i64 {
    if v.len < 2 { return v.len; }
    var e = 2;
    if F(v[1], v[0]) {
        while e < v.len {
            if !F(v[e], v[e - 1]) { break; }
            e += 1;
        }
        reverse(v[..e]);
    } else {
        while e < v.len {
            if F(v[e], v[e - 1]) { break; }
            e += 1;
        }
    }
    return e;
}

// The index of the median of v[a], v[b] and v[c].
fn sort_median3<T, F>(v: T[:], a: i64, b: i64, c: i64) -> i64 {
    let x = F(v[a], v[b]);
    if x != F(v[a], v[c]) { return a; }
    // v[a] goes before both others (x) or after both: the median is the
    // first of the other two, or the last.
    if F(v[b], v[c]) != x { return c; }
    return b;
}

// A pivot for v, at least 8 long: the median of elements at 0, 4/8 and 7/8
// of the way, and from 128 elements on the median of three such medians,
// each over its own eighth of v.
fn sort_pivot<T, F>(v: T[:]) -> i64 {
    let n8 = v.len / 8;
    let a = 0;
    let b = n8 * 4;
    let c = n8 * 7;
    if v.len < 128 { return sort_median3(v, a, b, c) { x, y => F(x, y) }; }
    let m8 = n8 / 8;
    let ma = sort_median3(v, a, a + m8 * 4, a + m8 * 7) { x, y => F(x, y) };
    let mb = sort_median3(v, b, b + m8 * 4, b + m8 * 7) { x, y => F(x, y) };
    let mc = sort_median3(v, c, c + m8 * 4, c + m8 * 7) { x, y => F(x, y) };
    return sort_median3(v, ma, mb, mc) { x, y => F(x, y) };
}

// Moves the elements x of v[1..] with F(x, v[0]) to the front of v[1..] and
// returns how many there are; v[0] is the pivot and stays. Every step swaps
// and advances the boundary by the comparison's outcome, so the loop has no
// branch on the data (a branchless Lomuto partition).
fn sort_partition<T, F>(v: T[:]) -> i64 {
    let p: T = v[0];
    var lt = 1;
    for i in 1..v.len {
        let x: T = v[i];
        v[i] .= v[lt];
        v[lt] .= x;
        lt += if F(x, p) { 1 } else { 0 };
    }
    return lt - 1;
}

// Heapsort: O(n log n) whatever the input, for ranges partitioning keeps
// splitting badly.
fn sort_heap<T, F>(v: T[:]) {
    var i = v.len / 2;
    while i > 0 {
        i -= 1;
        sift_down(v, i) { a, b => F(b, a) };
    }
    var end = v.len;
    while end > 1 {
        end -= 1;
        swap_at(v, 0, end);
        sift_down(v[..end], 0) { a, b => F(b, a) };
    }
}

// Unstable, in place, no allocation: a pattern-defeating quicksort after
// pdqsort and Rust's ipnsort. Input already in order, or in strictly
// descending order, takes one pass. Otherwise each round partitions a range
// around a median pivot without branching on the comparisons, defers the
// larger side on a stack of ranges (at most log2(n) of them) and goes on
// with the smaller one. Everything left of a range goes before or with
// everything in it, so a range whose pivot does not go after the element
// just before the range has nothing that goes before the pivot: one
// partition moves the elements equal to the pivot to the front, where they
// are done, and many equal keys cost linear passes rather than n log n. A
// range still being partitioned 2 log2(n) rounds deep is heapsorted, which
// bounds the worst case at O(n log n). Ranges of 10 or fewer are insertion
// sorted: its mispredicted loop exits make it slower than partitioning
// above that.
fn sort<T>(xs: T[:]) { sort(xs) { a, b => a < b } }
fn sort<T, F>(xs: T[:]) {
    let n = xs.len;
    if n <= 10 {
        sort_insertion(xs) { a, b => F(a, b) };
        return;
    }
    let r = sort_run(xs) { a, b => F(a, b) };
    if r == n { return; }
    var limit = 2 * (63 - clz(n as u64));
    var st: i64[..144] = [];   // lo, hi, limit per deferred range
    var lo = 0;
    var hi = n;
    loop {
        let v = xs[lo..hi];
        if v.len > 10 && limit > 0 {
            limit -= 1;
            swap_at(v, 0, sort_pivot(v) { a, b => F(a, b) });
            if lo > 0 && !F(xs[lo - 1], v[0]) {
                let m = sort_partition(v) { a, b => !F(b, a) };
                swap_at(v, 0, m);
                lo += m + 1;
                continue;
            }
            let m = sort_partition(v) { a, b => F(a, b) };
            swap_at(v, 0, m);
            if m < v.len - 1 - m {
                st.push(lo + m + 1);
                st.push(hi);
                st.push(limit);
                hi = lo + m;
            } else {
                st.push(lo);
                st.push(lo + m);
                st.push(limit);
                lo += m + 1;
            }
            continue;
        }
        if v.len > 10 {
            sort_heap(v) { a, b => F(a, b) };
        } else {
            sort_insertion(v) { a, b => F(a, b) };
        }
        if st.len == 0 { return; }
        limit = st.pop();
        hi = st.pop();
        lo = st.pop();
    }
}

// Merges the sorted runs l and r into d, as long as both; on ties l's
// element comes first. Runs already in order are copied. Where the output
// switches between the runs often, as on random input, a branch on each
// comparison mispredicts about every other step, so the step selects its
// element and side with conditional moves instead. Where it rarely
// switches, a predicted branch runs ahead of the comparisons, which matters
// most for comparators that load what they compare. `chaotic` chooses the
// form, and the merge leaves its own verdict in it for the next one.
fn sort_merge<T, F>(l: T[:], r: T[:], d: T[:], chaotic: bool&) {
    if !F(r[0], l[l.len - 1]) {
        copy_from(d[..l.len], l);
        copy_from(d[l.len..], r);
        return;
    }
    var a = 0;
    var b = 0;
    var k = 0;
    var switches = 0;
    var last_r = false;
    if chaotic {
        while a < l.len && b < r.len {
            let take_r = F(r[b], l[a]);
            d[k] .= if take_r { r[b] } else { l[a] };
            if take_r { b += 1; } else { a += 1; }
            if take_r != last_r { switches += 1; }
            last_r = take_r;
            k += 1;
        }
    } else {
        while a < l.len && b < r.len {
            if F(r[b], l[a]) {
                d[k] .= r[b];
                b += 1;
                if !last_r { switches += 1; }
                last_r = true;
            } else {
                d[k] .= l[a];
                a += 1;
                if last_r { switches += 1; }
                last_r = false;
            }
            k += 1;
        }
    }
    chaotic = switches * 4 > k;
    if a < l.len {
        copy_from(d[k..], l[a..]);
    } else {
        copy_from(d[k..], r[b..]);
    }
}

// Stable: a natural merge sort. One pass finds the runs, elements in order
// or in strictly descending order (reversed), extending each run shorter
// than 16 by insertion sort; then passes merge neighboring runs in pairs,
// alternating between xs and one temporary of xs.len elements on a fresh
// stack, so that no pass copies back. The first pass merges out of the
// temporary where the number of passes is odd, so that the last one lands
// in xs. Input that is one run takes the first pass alone, and 20 or fewer
// elements are insertion sorted; neither allocates.
fn stable_sort<T>(xs: T[:]) { stable_sort(xs) { a, b => a < b } }
fn stable_sort<T, F>(xs: T[:]) {
    let n = xs.len;
    if n <= 20 {
        sort_insertion(xs) { a, b => F(a, b) };
        return;
    }
    var r = sort_run(xs) { a, b => F(a, b) };
    if r == n { return; }
    // The end of every run, in order.
    var ends: i64[>..] = [];
    var lo = 0;
    loop {
        let v = xs[lo..];
        if r < 16 && r < v.len {
            r = min(16, v.len);
            sort_insertion(v[..r]) { a, b => F(a, b) };
        }
        lo += r;
        ends.push(lo);
        if lo >= n { break; }
        r = sort_run(xs[lo..]) { a, b => F(a, b) };
    }
    var tmp: T[>..] = [];
    tmp.append(xs);
    var passes = 0;
    var runs = ends.len;
    while runs > 1 {
        runs = (runs + 1) / 2;
        passes += 1;
    }
    var into_tmp = passes % 2 == 0;
    var chaotic = true;
    while ends.len > 1 {
        let src: T[:] = if into_tmp { xs } else { tmp };
        let dst: T[:] = if into_tmp { tmp } else { xs };
        var start = 0;
        var w = 0;
        var i = 0;
        while i < ends.len {
            let mid = ends[i];
            var end = mid;
            if i + 1 < ends.len {
                end = ends[i + 1];
                sort_merge(src[start..mid], src[mid..end], dst[start..end], chaotic) { a, b => F(a, b) };
            } else {
                copy_from(dst[start..end], src[start..end]);
            }
            ends[w] = end;
            w += 1;
            start = end;
            i += 2;
        }
        ends.resize(w);
        into_tmp = !into_tmp;
    }
}

// ---- arrays: changing the length -------------------------------------------------
// `xs: A&` binds the whole array, so each instantiates only for array kinds
// that have the operations it uses.

fn push_n<A, T>(xs: A&, v: T, n: i64) { for i in n { xs.push(v); } }

fn insert_at<A, T>(xs: A&, i: i64, v: T) {
    xs.push(v);
    var j = xs.len - 1;
    while j > i {
        xs[j] .= xs[j - 1];
        j -= 1;
    }
    xs[i] .= v;
}

// Removes and returns xs[i], shifting the rest down. The result is a copy
// of the value, as `let v = xs[i]` makes one (of the pointee, for a
// reference element), here and in swap_remove and heap_pop.
fn remove_at<A>(xs: A&, i: i64) {
    let v = xs[i];
    var j = i;
    while j + 1 < xs.len {
        xs[j] .= xs[j + 1];
        j += 1;
    }
    xs.pop();
    return v;
}

// Removes and returns xs[i] in O(1), moving the last element into its place.
fn swap_remove<A>(xs: A&, i: i64) {
    let v = xs[i];
    xs[i] .= xs[xs.len - 1];
    xs.pop();
    return v;
}

// Keeps the elements with F(x), in order.
fn retain<A, F>(xs: A&) {
    var w = 0;
    for i in xs.len {
        if F(xs[i]) {
            xs[w] .= xs[i];
            w += 1;
        }
    }
    xs.resize(w);
}

// Drops adjacent duplicates (sort first to drop all).
fn dedup<A>(xs: A&) {
    if xs.len == 0 { return; }
    var w = 1;
    var i = 1;
    while i < xs.len {
        if !(xs[i] == xs[w - 1]) {
            xs[w] .= xs[i];
            w += 1;
        }
        i += 1;
    }
    xs.resize(w);
}

// A binary min-heap by < (or by F(a, b), "a goes before b"). The sifts move
// a hole rather than swapping: the element being placed waits in a local,
// each level moves one element into the hole, and the element is stored once
// where the hole stops. For a comparator that is a strict weak order, every
// operation leaves the layout that swapping the element along would.
fn heap_push<A, T>(xs: A&, v: T) { heap_push(xs, v) { a, b => a < b } }
fn heap_push<A, T, F>(xs: A&, v: T) {
    xs.push(v);
    sift_up(xs, xs.len - 1) { a, b => F(a, b) };
}

// Moves xs[start] towards the root past every element it goes before. The
// element is read back from the array rather than taken from heap_push's v,
// whose type may differ from the elements' (an i32 pushed into i64s), and
// held in a T, the element type, which keeps a reference element itself.
fn sift_up<T, F>(xs: T[:], start: i64) {
    var i = start;
    let x: T = xs[i];
    while i > 0 {
        let p = (i - 1) / 2;
        if !F(x, xs[p]) { break; }
        xs[i] .= xs[p];
        i = p;
    }
    xs[i] .= x;
}

fn sift_down<T, F>(xs: T[:], start: i64) {
    let n = xs.len;
    var i = start;
    if 2 * i + 1 >= n { return; }   // A leaf, or a start past the end, is not read.
    let x: T = xs[i];
    loop {
        let l = 2 * i + 1;
        if l >= n { break; }
        var m = l;
        let r = l + 1;
        if r < n && F(xs[r], xs[l]) { m = r; }
        if !F(xs[m], x) { break; }
        xs[i] .= xs[m];
        i = m;
    }
    xs[i] .= x;
}

// The hole left at the root walks down to a leaf along the child that goes
// first, and the last element then sifts up from there, as in libstdc++ and
// Rust: the last element nearly always belongs near the bottom, so this
// takes about one comparison per level where sifting it down takes two.
fn heap_pop<A>(xs: A&) { heap_pop(xs) { a, b => a < b } }
fn heap_pop<A, F>(xs: A&) {
    let top = xs[0];
    sift_hole(xs) { a, b => F(a, b) };
    // Popped after the sift: for an array of references the checker rejects
    // a pop that a use of the array follows (implementation.md §10).
    xs.pop();
    return top;
}

// Fills the hole heap_pop leaves at the root of xs[..n] with x = xs[n], the
// element it pops off the end afterwards; x is held in a T, the element
// type, which keeps a reference element itself.
fn sift_hole<T, F>(xs: T[:]) {
    let n = xs.len - 1;
    if n == 0 { return; }
    let x: T = xs[n];
    var i = 0;
    var c = 1;
    while c < n - 1 {
        if F(xs[c + 1], xs[c]) { c += 1; }
        xs[i] .= xs[c];
        i = c;
        c = 2 * c + 1;
    }
    if c == n - 1 {
        xs[i] .= xs[c];
        i = c;
    }
    // Going up, x passes every element that does not go before it, ties
    // included, and stops below the first that does: where sifting it down
    // from the root would have stopped.
    while i > 0 {
        let p = (i - 1) / 2;
        if F(xs[p], x) { break; }
        xs[i] .= xs[p];
        i = p;
    }
    xs[i] .= x;
}

fn make_heap<A>(xs: A&) { make_heap(xs) { a, b => a < b } }
fn make_heap<A, F>(xs: A&) {
    var i = xs.len / 2;
    while i > 0 {
        i -= 1;
        sift_down(xs, i) { a, b => F(a, b) };
    }
}

// ---- strings ---------------------------------------------------------------------
// Plain rendering is the builtin `format`; these add control and parsing.

// Digits of v in the base (2..36), right-aligned in `width` with `pad`,
// appended to `out`, any u8 array that grows (u8[>..], or a limited u8[..k]).
// Base ten is the builtin text of the integer, the runtime's digit loop
// writing straight into `out`; other bases divide by the `base` parameter,
// a real division per digit. A base outside 2..36 is a contract violation.
fn format_uint<B>(out: B&, v: u64, base: i64 = 10, width: i64 = 0, padc: u8 = ' ') {
    if base < 2 || base > 36 { abort("format_uint: base out of range"); }
    if base == 10 {
        if width > 1 {
            var n = 1;
            var x = v;
            while x >= 10 {
                x /= 10;
                n += 1;
            }
            var padn = width - n;
            while padn > 0 {
                out.push(padc);
                padn -= 1;
            }
        }
        format(out, v);
        return;
    }
    var digits: u8[..64] = [];
    var x = v;
    if x == 0 { digits.push('0'); }
    let b = base as u64;
    while x > 0 {
        let d = (x % b) as i64;
        var c: u8 = 0;
        if d < 10 { c = ('0' + d) as u8; } else { c = ('a' + d - 10) as u8; }
        digits.push(c);
        x = x / b;
    }
    var padn = width - digits.len;
    while padn > 0 {
        out.push(padc);
        padn -= 1;
    }
    each_rev(digits) { out.push(it); };
}

// The sign goes in front of any padding: -0042. The magnitude is taken in
// unsigned arithmetic, which holds i64.min's. A base outside 2..36 is a
// contract violation.
fn format_int<B>(out: B&, v: i64, base: i64 = 10, width: i64 = 0, padc: u8 = ' ') {
    if base < 2 || base > 36 { abort("format_int: base out of range"); }
    if v < 0 {
        out.push('-');
        format_uint(out, 0 - v as! u64, base, width - 1, padc);
    } else {
        format_uint(out, v as u64, base, width, padc);
    }
}

// ULEB128 (§3.6), the encoding an image's framing prefix uses
// (docs/design/serialization.md): what to_bytes writes in front of an
// array's bytes, so that a reader of a stream or a file can size its read
// before it has the whole image. A negative v goes out as its 64 bits, ten
// bytes (`as!`, since that conversion changes the value on purpose).
fn format_uleb<B>(out: B&, v: i64) {
    var x = v as! u64;
    loop {
        let b = (x & 0x7f) as u8;
        x >>= 7;
        if x == 0 { out.push(b); return; }
        out.push(b | 0x80);
    }
}

// The ULEB128 at the front of s: its value and its byte count, or 0, 0 when
// the bytes do not hold one (unterminated, past the 64-bit range, or longer
// than the shortest encoding, which is the only one §3.6 and from_bytes
// accept). Bit 63 comes back as the sign, as format_uleb wrote it (`as!`
// again).
fn parse_uleb(s: u8[:]) -> i64, i64 {
    var v = 0 as u64;
    var shift = 0;
    var i = 0;
    while i < s.len && i < 10 {
        let b = s[i];
        if shift > 63 || (shift == 63 && (b & 0x7e) != 0) { return 0, 0; }
        v |= (b & 0x7f) as u64 << shift;
        i++;
        if b < 0x80 {
            if b == 0 && shift > 0 { return 0, 0; }
            return v as! i64, i;
        }
        shift += 7;
    }
    return 0, 0;
}

// v with a fixed number of decimals, its exact value rounded half up;
// infinities and NaN in their text form (§3.7).
fn format_flt<B>(out: B&, v: f64, decimals: i64) {
    if v != v || v - v != 0.0 {
        format(out, v);
        return;
    }
    var x = v;
    // The sign bit rather than x < 0.0: -0.0 writes its sign, as printf does.
    if (float_text::bits_of(x) >> 63) != 0 {
        out.push('-');
        x = -x;
    }
    let d = max(decimals, 0);
    // x * 10^d, below 2^52, is x's scaled value rounded once, by at most
    // y * 2^-53, and its fraction is exact. Only a fraction that close to
    // a half can round the other way than the exact value would, and then
    // the digits are worked out exactly. `as!`: the floor drops the
    // fraction on purpose.
    if d <= 18 {
        let y = x * float_text::POW10[d];
        if y < 4503599627370496.0 {
            let n = y as! i64;
            let frac = y - n;
            if abs(frac - 0.5) > y * 2.3e-16 {
                let scaled = if frac >= 0.5 { n + 1 } else { n };
                let iscale = float_text::POW10_U64[d] as i64;
                format_uint(out, (scaled / iscale) as u64, 10, 0, ' ');
                if d > 0 {
                    out.push('.');
                    format_uint(out, (scaled % iscale) as u64, 10, d, '0');
                }
                return;
            }
        }
    }
    format_flt_exact(out, x, d);
}

// The decimal digits of x, finite and not negative, rounded half up at d
// places. x is m * 2^e, which is the integer m * 2^e for e >= 0 and
// m * 5^-e / 10^-e otherwise, so the product, worked out in limbs of nine
// digits, holds every digit of x: up to 309 before the point and 767
// significant ones after it.
fn format_flt_exact<B>(out: B&, x: f64, d: i64) {
    let b = float_text::bits_of(x);
    let be = ((b >> 52) & 0x7FF) as i64;
    var m = b & 0xFFFFFFFFFFFFF;
    var e = -1074;
    if be > 0 {
        m |= 0x10000000000000;
        e = be - 1075;
    }
    var limbs: u64[>..] = [m % 1000000000, (m / 1000000000) % 1000000000, m / 1000000000000000000];
    var point = 0;
    if e >= 0 {
        while e > 0 {
            let s = min(e, 29);
            format_flt_mul(limbs, (1 as u64) << s);
            e -= s;
        }
    } else {
        point = -e;
        var k = point;
        while k > 0 {
            let s = min(k, 13);
            format_flt_mul(limbs, float_text::POW5[s]);
            k -= s;
        }
    }
    // The digits, most significant first, with at least one before the
    // point.
    var digits: u8[>..] = [];
    var top = limbs.len - 1;
    while top > 0 && limbs[top] == 0 { top -= 1; }
    format_uint(digits, limbs[top], 10, 0, ' ');
    var i = top;
    while i > 0 {
        i -= 1;
        format_uint(digits, limbs[i], 10, 9, '0');
    }
    if digits.len <= point {
        var lead: u8[>..] = [];
        push_n(lead, '0', point + 1 - digits.len);
        lead.append(digits);
        digits.resize(0);
        digits.append(lead);
    }
    // Keep d places; a dropped first digit of 5 or more rounds up, carrying
    // through nines, and past the first digit as a new leading 1.
    let whole = digits.len - point;
    var keep = whole + min(d, point);
    if d < point && digits[keep] >= '5' {
        var j = keep;
        loop {
            if j == 0 {
                insert_at(digits, 0, '1');
                keep += 1;
                break;
            }
            j -= 1;
            if digits[j] != '9' {
                digits[j] += 1;
                break;
            }
            digits[j] = '0';
        }
    }
    let int_end = keep - min(d, point);
    out.append(digits[..int_end]);
    if d > 0 {
        out.push('.');
        out.append(digits[int_end..keep]);
        push_n(out, '0', d - min(d, point));
    }
}

// limbs * f, for f below 2^31: each limb is below 10^9, so limb * f plus
// the carry stays below 2^63.
fn format_flt_mul(limbs: u64[>..]&, f: u64) {
    var carry: u64 = 0;
    for i in limbs.len {
        let t = limbs[i] * f + carry;
        limbs[i] = t % 1000000000;
        carry = t / 1000000000;
    }
    while carry > 0 {
        limbs.push(carry % 1000000000);
        carry /= 1000000000;
    }
}

// The value of digit c in base, with letters of either case from 10; -1 if
// c is not a digit below base.
fn parse_digit(c: u8, base: i64) -> i64 {
    let x = c as i64;
    var d = -1;
    if x >= '0' && x <= '9' { d = x - '0'; }
    else if x >= 'a' && x <= 'z' { d = x - 'a' + 10; }
    else if x >= 'A' && x <= 'Z' { d = x - 'A' + 10; }
    if d >= base { return -1; }
    return d;
}

// An optionally signed whole-string integer; false on anything else,
// including a value outside i64 or a base outside 2..36.
fn parse_int(s: u8[:], base: i64 = 10) -> i64, bool {
    if base < 2 || base > 36 { return 0, false; }
    var i = 0;
    var neg = false;
    if s.len > 0 && (s[0] == '-' || s[0] == '+') {
        neg = s[0] == '-';
        i = 1;
    }
    if i >= s.len { return 0, false; }
    // The magnitude accumulates as a negative number: -2^63 has no positive
    // counterpart, while every other magnitude has a negative one. `d < base`
    // is checked first, so `base` is positive in the overflow test; dividing
    // truncates toward zero, which is the ceiling for these negative bounds.
    let min = -9223372036854775807 - 1;
    var v = 0;
    while i < s.len {
        let d = parse_digit(s[i], base);
        if d < 0 { return 0, false; }
        if v < (min + d) / base { return 0, false; }
        v = v * base - d;
        i += 1;
    }
    if !neg {
        if v == min { return 0, false; }
        v = -v;
    }
    return v, true;
}

// A whole-string integer with an optional '+'; false on anything else,
// including '-' or a value outside u64, or a base outside 2..36.
fn parse_uint(s: u8[:], base: i64 = 10) -> u64, bool {
    if base < 2 || base > 36 { return 0, false; }
    var i = 0;
    if s.len > 0 && s[0] == '+' { i = 1; }
    if i >= s.len { return 0, false; }
    let max: u64 = 18446744073709551615;
    var v: u64 = 0;
    while i < s.len {
        let d = parse_digit(s[i], base);
        if d < 0 { return 0, false; }
        let b = base as u64;
        let du = d as u64;
        if v > (max - du) / b { return 0, false; }
        v = v * b + du;
        i += 1;
    }
    return v, true;
}

// A decimal float with optional sign, fraction and exponent, or the inf,
// -inf and nan that print writes; correctly rounded, false otherwise.
fn parse_flt(s: u8[:]) -> f64, bool {
    var i = 0;
    var neg = false;
    if s.len > 0 && (s[0] == '-' || s[0] == '+') {
        neg = s[0] == '-';
        i = 1;
    }
    // The non-finite spellings print and format write: inf and -inf, and
    // nan, which they never write negative.
    if i < s.len {
        let rest = s[i..];
        if rest == "inf" {
            return if neg { -1.0 / 0.0 } else { 1.0 / 0.0 }, true;
        }
        if i == 0 && rest == "nan" {
            return 0.0 / 0.0, true;
        }
    }
    // The significant digits as one integer, with the decimal exponent
    // adjusted for the digits after the point, so the value is
    // mant * 10^exp10. One test per digit (the u8 subtraction wraps below
    // '0'), and the digits are counted from positions.
    let start = i;
    var mant: u64 = 0;
    while i < s.len {
        let d = s[i] - '0';
        if d >= 10 { break; }
        mant = mant * 10 + d;
        i += 1;
    }
    let whole = mant;
    var digits = i - start;
    var frac_digits = 0;
    if i < s.len && s[i] == '.' {
        i += 1;
        let fstart = i;
        while i < s.len {
            let d = s[i] - '0';
            if d >= 10 { break; }
            mant = mant * 10 + d;
            i += 1;
        }
        frac_digits = i - fstart;
        digits += frac_digits;
    }
    if digits == 0 { return 0.0, false; }
    var exp10 = -frac_digits;
    // Up to 19 digits fit a u64 exactly. With no exponent either, the value
    // is that integer over a power of ten. Up to 2^53 the integer converts
    // exactly, so the division by an exact power of ten is the one rounding,
    // and with no fraction the conversion is. Converting as an i64 takes one
    // instruction where a u64 takes several on x86-64, and TinyCC's u64
    // conversion can be an ulp off from 2^63 on: larger integers go on to
    // quick.
    if digits <= 19 && i == s.len && mant >> 63 == 0
       && (frac_digits == 0 || mant <= float_text::MAX_EXACT) {
        var v: f64 = mant as! i64;
        if exp10 < 0 { v /= float_text::POW10[-exp10]; }
        if neg { v = -v; }
        return v, true;
    }
    let end = i;
    if i < s.len && (s[i] == 'e' || s[i] == 'E') {
        i += 1;
        var eneg = false;
        if i < s.len && (s[i] == '-' || s[i] == '+') {
            eneg = s[i] == '-';
            i += 1;
        }
        var e = 0;
        var edigits = 0;
        while i < s.len && s[i] >= '0' && s[i] <= '9' {
            if e < 100000 { e = e * 10 + (s[i] - '0'); }
            edigits += 1;
            i += 1;
        }
        if edigits == 0 { return 0.0, false; }
        exp10 += if eneg { -e } else { e };
    }
    if i != s.len { return 0.0, false; }
    // What quick leaves open, and more than 19 digits, on which mant
    // wrapped, nearest settles from the digits themselves.
    var v = 0.0;
    var settled = false;
    if digits <= 19 { v, settled = float_text::quick(mant, exp10, whole, frac_digits, end == s.len); }
    guard settled else {
        let m, taken, dropped = float_text::significant(s, start, end);
        let x = float_text::nearest(s, start, end, exp10, m, taken, dropped);
        return if neg { -x } else { x }, true;
    }
    if neg { v = -v; }
    return v, true;
}

// Bytewise lexicographic: -1, 0, 1.
fn compare(a: u8[:], b: u8[:]) -> i64 {
    let n = min(a.len, b.len);
    for i in n {
        if a[i] < b[i] { return -1; }
        if b[i] < a[i] { return 1; }
    }
    if a.len < b.len { return -1; }
    if b.len < a.len { return 1; }
    return 0;
}

fn is_space(c: u8) -> bool {
    c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\x0b' || c == '\x0c'
}

// ASCII character classes, as C's <ctype.h> has them in the C locale: no
// byte from 0x80 up is in any of them. They are declared into a namespace
// of their own, `ascii`, which keeps such common names out of the global
// one. u8 arithmetic wraps, so each range test is one subtraction and one
// compare, and `c | 32` folds an upper-case letter onto its lower case.
fn ascii::is_digit(c: u8) -> bool { c - '0' < 10 }
fn ascii::is_alpha(c: u8) -> bool { (c | 32) - 'a' < 26 }
fn ascii::is_alnum(c: u8) -> bool { is_digit(c) || is_alpha(c) }

// The value of a hexadecimal digit, either case: 0 to 15, -1 for any other
// byte.
fn ascii::hex_value(c: u8) -> i64 {
    if c - '0' < 10 { return c - '0'; }
    let lower = c | 32;
    if lower - 'a' < 6 { return lower - 'a' + 10; }
    return -1;
}

// ASCII whitespace trimmed: a sub-slice of s, no copy.
fn trim_start(s: u8[:]) -> u8[:] {
    var i = 0;
    while i < s.len && is_space(s[i]) { i += 1; }
    return s[i..];
}
fn trim_end(s: u8[:]) -> u8[:] {
    var e = s.len;
    while e > 0 && is_space(s[e - 1]) { e -= 1; }
    return s[..e];
}
fn trim(s: u8[:]) -> u8[:] { trim_end(trim_start(s)) }

// The parts between separators, as slices into s; empty parts are kept. The
// parts are read-only views, so the same function serves a literal and a
// buffer alike (§9.5).
fn split(s: u8[:], sep: u8) -> const u8[:][>..] {
    var out: const u8[:][>..] = [];
    var start = 0;
    for c, i in s {
        if c == sep {
            out.push(s[start..i]);
            start = i + 1;
        }
    }
    out.push(s[start..]);
    return out;
}
// A separator of several bytes, matched from the left, so occurrences never
// overlap; an empty one leaves s whole.
fn split(s: u8[:], sep: u8[:]) -> const u8[:][>..] {
    var out: const u8[:][>..] = [];
    if sep.len == 0 {
        out.push(s);
        return out;
    }
    var start = 0;
    var i = 0;
    while i + sep.len <= s.len {
        if s[i..i + sep.len] == sep {
            out.push(s[start..i]);
            i += sep.len;
            start = i;
        } else {
            i += 1;
        }
    }
    out.push(s[start..]);
    return out;
}

// F(part) for each part, without building the array.
fn each_split<F>(s: u8[:], sep: u8) {
    var start = 0;
    for c, i in s {
        if c == sep {
            F(s[start..i]);
            start = i + 1;
        }
    }
    F(s[start..]);
}
fn each_split<F>(s: u8[:], sep: u8[:]) {
    if sep.len == 0 {
        F(s);
        return;
    }
    var start = 0;
    var i = 0;
    while i + sep.len <= s.len {
        if s[i..i + sep.len] == sep {
            F(s[start..i]);
            i += sep.len;
            start = i;
        } else {
            i += 1;
        }
    }
    F(s[start..]);
}

// The parts before and after the first sep, as slices into s, and true; or
// s whole, an empty slice and false when sep is not in s. An empty sep is
// never found, as split has it: s, "", false.
fn split_once(s: u8[:], sep: u8) -> const u8[:], const u8[:], bool {
    let i = position(s, sep);
    if i < 0 { return s, s[s.len..], false; }
    return s[..i], s[i + 1..], true;
}
fn split_once(s: u8[:], sep: u8[:]) -> const u8[:], const u8[:], bool {
    let i = if sep.len == 0 { -1 } else { find(s, sep) };
    if i < 0 { return s, s[s.len..], false; }
    return s[..i], s[i + sep.len..], true;
}

// The words of s, as slices into it: the runs of bytes between ASCII
// whitespace (is_space, as trim), so no word is empty.
fn words(s: u8[:]) -> const u8[:][>..] {
    var out: const u8[:][>..] = [];
    var i = 0;
    while i < s.len {
        while i < s.len && is_space(s[i]) { i += 1; }
        let start = i;
        while i < s.len && !is_space(s[i]) { i += 1; }
        if i > start { out.push(s[start..i]); }
    }
    return out;
}

// F(word) for each word, without building the array.
fn each_word<F>(s: u8[:]) {
    var i = 0;
    while i < s.len {
        while i < s.len && is_space(s[i]) { i += 1; }
        let start = i;
        while i < s.len && !is_space(s[i]) { i += 1; }
        if i > start { F(s[start..i]); }
    }
}

// The parts with sep between them, appended to out; T any u8 array or slice type.
fn join<T>(out: u8[>..]&, parts: T[:], sep: u8[:]) {
    for p, i in parts {
        if i > 0 { out.append(sep); }
        out.append(p);
    }
}

// s with every occurrence of `old` replaced by `with`, appended to out.
fn format_replaced(out: u8[>..]&, s: u8[:], old: u8[:], with: u8[:]) {
    if old.len == 0 {
        out.append(s);
        return;
    }
    var start = 0;
    var i = 0;
    while i + old.len <= s.len {
        if s[i..i + old.len] == old {
            out.append(s[start..i]);
            out.append(with);
            i += old.len;
            start = i;
        } else {
            i += 1;
        }
    }
    out.append(s[start..]);
}

// F(codepoint) for each UTF-8 sequence. Malformed bytes yield 0xFFFD, one
// for each maximal subpart, as Unicode (§3.9) and the WHATWG decoder count
// them: a lead byte and the continuation bytes that fit it, up to the first
// that does not, which then starts the next sequence.
fn each_utf8<F>(s: u8[:]) {
    var i = 0;
    while i < s.len {
        let b = s[i] as i64;
        if b < 0x80 {
            F(b);
            i += 1;
            continue;
        }
        // The length the lead byte announces, its payload bits, and the
        // range of its second byte, which rules out overlong forms,
        // surrogates and code points past 0x10FFFF (Unicode Table 3-7). A
        // byte that cannot lead has n = 0 and is malformed alone.
        var n = 0;
        var cp = 0;
        var lo = 0x80;
        var hi = 0xBF;
        if b >= 0xC2 && b <= 0xDF {
            n = 2;
            cp = b & 0x1F;
        } else if b >= 0xE0 && b <= 0xEF {
            n = 3;
            cp = b & 0x0F;
            if b == 0xE0 { lo = 0xA0; } else if b == 0xED { hi = 0x9F; }
        } else if b >= 0xF0 && b <= 0xF4 {
            n = 4;
            cp = b & 0x07;
            if b == 0xF0 { lo = 0x90; } else if b == 0xF4 { hi = 0x8F; }
        }
        var k = 1;
        while k < n && i + k < s.len {
            let c = s[i + k] as i64;
            if c < lo || c > hi { break; }
            cp = (cp << 6) | (c & 0x3F);
            lo = 0x80;
            hi = 0xBF;
            k += 1;
        }
        if k == n { F(cp); } else { F(0xFFFD); }
        i += k;
    }
}

// The UTF-8 bytes of a code point; 0xFFFD's for one below zero or past
// 0x10FFFF. A surrogate is written as the three bytes of its own code,
// which json keeps a lone \u escape as.
fn push_utf8(out: u8[>..]&, cp: i64) {
    var c = cp;
    if c < 0 || c > 0x10FFFF { c = 0xFFFD; }
    if c < 0x80 {
        out.push(c as u8);
    } else if c < 0x800 {
        out.push((0xC0 | (c >> 6)) as u8);
        out.push((0x80 | (c & 0x3F)) as u8);
    } else if c < 0x10000 {
        out.push((0xE0 | (c >> 12)) as u8);
        out.push((0x80 | ((c >> 6) & 0x3F)) as u8);
        out.push((0x80 | (c & 0x3F)) as u8);
    } else {
        out.push((0xF0 | (c >> 18)) as u8);
        out.push((0x80 | ((c >> 12) & 0x3F)) as u8);
        out.push((0x80 | ((c >> 6) & 0x3F)) as u8);
        out.push((0x80 | (c & 0x3F)) as u8);
    }
}

// ---- float text ------------------------------------------------------------------

// What parse_flt and json read decimal floats with, and json writes them
// with: powers of ten, 128-bit products, and the double nearest to a
// decimal, found exactly. They are declared into a namespace of their own,
// `float_text`, which keeps their names out of the global one.

// 10^0 .. 10^22, each exact in binary64. The tables are `const`, static C
// data rather than members of each program instance's globals.
const float_text::POW10: f64[23] = [1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11,
                                    1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21,
                                    1e22];

// The powers of ten and of five that fit a u64.
const float_text::POW10_U64: u64[20] = [1, 10, 100, 1000, 10000, 100000, 1000000, 10000000,
                                        100000000, 1000000000, 10000000000, 100000000000,
                                        1000000000000, 10000000000000, 100000000000000,
                                        1000000000000000, 10000000000000000, 100000000000000000,
                                        1000000000000000000, 10000000000000000000];
const float_text::POW5: u64[28] = [1, 5, 25, 125, 625, 3125, 15625, 78125, 390625, 1953125, 9765625,
                                   48828125, 244140625, 1220703125, 6103515625, 30517578125,
                                   152587890625, 762939453125, 3814697265625, 19073486328125,
                                   95367431640625, 476837158203125, 2384185791015625,
                                   11920928955078125, 59604644775390625, 298023223876953125,
                                   1490116119384765625, 7450580596923828125];

// The bits of a double.
fn float_text::bits_of(x: f64) -> u64 {
    let a: f64[1] = [x];
    let b = bytes_of(a);
    return b[0] | (b[1] as u64) << 8 | (b[2] as u64) << 16 | (b[3] as u64) << 24 |
        (b[4] as u64) << 32 | (b[5] as u64) << 40 | (b[6] as u64) << 48 | (b[7] as u64) << 56;
}

// a * b in 128 bits: the high and the low half.
fn float_text::mul_wide(a: u64, b: u64) -> u64, u64 {
    let a0 = a & 0xFFFFFFFF;
    let a1 = a >> 32;
    let b0 = b & 0xFFFFFFFF;
    let b1 = b >> 32;
    let p00 = a0 * b0;
    let p01 = a0 * b1;
    let p10 = a1 * b0;
    let mid = (p00 >> 32) + (p01 & 0xFFFFFFFF) + (p10 & 0xFFFFFFFF);
    return a1 * b1 + (p01 >> 32) + (p10 >> 32) + (mid >> 32), (mid << 32) | (p00 & 0xFFFFFFFF);
}

// 2^53: the integers up to it are exact in binary64.
let float_text::MAX_EXACT: u64 = 9007199254740992;

// v * 10^e, in steps of an exact power of ten.
fn float_text::scale(v: f64, e: i64) -> f64 {
    var x = v;
    var k = e;
    while k > 22 { x *= 1e22; k -= 22; }
    while k < -22 { x /= 1e22; k += 22; }
    if k > 0 { x *= POW10[k]; } else if k < 0 { x /= POW10[-k]; }
    return x;
}

// -- reading

// The double nearest to mant * 10^exp10, mant of at most 19 digits, and
// whether that settles it; `whole` is the integer of the digits before a
// point, frac_digits how many follow it, and `plain` that no exponent
// does. Where mant is at most 2^53 and the exponent at most 22 either way,
// that integer and the power of ten that scales it are both exact, so the
// one multiply or divide is correctly rounded (Clinger's fast path). Where
// mant is more, as 17 significant digits make, a plain decimal whose whole
// part w and fraction's digits f make at most 2^53 each is w + f / 10^k:
// f / 10^k is rounded once, and adding w rounds again, which gives the
// correctly rounded sum unless the sum lies within an ulp of f / 10^k of a
// point halfway between two doubles. Rounding is monotonic, so if the sums
// with f / 10^k nudged an ulp down and up round alike, that is the answer.
// Any other number goes to eisel_lemire.
inline fn float_text::quick(mant: u64, exp10: i64, whole: u64, frac_digits: i64,
                            plain: bool) -> f64, bool {
    var v: f64 = mant;
    if mant <= MAX_EXACT && exp10 >= -22 && exp10 <= 22 {
        if exp10 > 0 { v *= POW10[exp10]; } else if exp10 < 0 { v /= POW10[-exp10]; }
        return v, true;
    }
    let frac = mant - whole * POW10_U64[frac_digits];
    if plain && frac_digits > 0 && whole <= MAX_EXACT && frac <= MAX_EXACT {
        let w: f64 = whole;
        let f: f64 = frac;
        let q = f / POW10[frac_digits];
        v = w + q * 0.9999999999999998;
        return v, v == w + q * 1.0000000000000002;
    }
    let x, ok = eisel_lemire(mant, exp10);
    return x, ok;
}

// The first 19 significant digits of text[from..to], decimal digits with
// perhaps a point among them, as an integer, how many digits those are,
// and how many significant digits follow them.
inline fn float_text::significant(text: u8[:], from: i64, to: i64) -> u64, i64, i64 {
    var mant: u64 = 0;
    var taken = 0;
    var dropped = 0;
    for c in text[from..to] {
        if c == '.' || (taken == 0 && c == '0') { continue; }
        if taken < 19 { mant = mant * 10 + (c - '0'); taken++; } else { dropped++; }
    }
    return mant, taken, dropped;
}

// The double nearest to D * 10^e10, D the digits text[from..to] (a point
// among them is passed over), of which `significant` gave mant, taken and
// dropped. Where mant holds all of D, and it and the power of ten that
// scales it are both exact, one multiply or divide is correctly rounded.
// Otherwise the value they give in steps is within a few ulps, and
// round_near, for a D all in mant and a power of ten up to 10^27 either
// way, eisel_lemire for one of those beyond that, or round_exact settles it.
fn float_text::nearest(text: u8[:], from: i64, to: i64, e10: i64, mant: u64, taken: i64,
                       dropped: i64) -> f64 {
    // A value other than zero is below 10^(digits + e10) and at least a
    // tenth of that.
    let digits = taken + dropped;
    let v: f64 = mant;
    if digits == 0 || digits + e10 < -324 { return 0.0; }
    if digits + e10 > 310 { return 1.0 / 0.0; }
    if dropped == 0 && mant <= MAX_EXACT && e10 >= -22 && e10 <= 22 { return scale(v, e10); }
    if dropped == 0 && e10 >= -27 && e10 <= 27 { return round_near(mant, e10, scale(v, e10)); }
    if dropped == 0 {
        let w, ok = eisel_lemire(mant, e10);
        if ok { return w; }
    }
    return round_exact(text, from, to, e10, scale(v, e10 + dropped));
}

// -- fast rounding

// The double nearest to mant * 10^exp10, by the Eisel-Lemire algorithm
// (Lemire, "Number Parsing at a Gigabyte per Second", 2021), as Go's strconv
// has it: mant, shifted to fill 64 bits, times the leading 64 bits of 10^exp10
// gives the double's 54 leading bits, unless the product's low bits are so
// near a carry that the 64 bits of 10^exp10 after those could change them;
// then those take part too. False, rarely, where even that leaves the
// rounding open, or the result would be subnormal or infinite: the exact
// path decides those.
fn float_text::eisel_lemire(mant: u64, exp10: i64) -> f64, bool {
    if mant == 0 { return 0.0, true; }
    guard exp10 >= POW10_128_MIN && exp10 < POW10_128_MIN + POW10_128.len / 2 else { return 0.0, false; }
    let lz = clz(mant);
    let m = mant << lz;
    // 217706 / 2^16 is log2(10) closely enough for every exp10 here.
    var exp2 = ((217706 * exp10) >> 16) + 64 + 1023 - lz;
    let row = 2 * (exp10 - POW10_128_MIN);
    var hi, lo = mul_wide(m, POW10_128[row]);
    if hi & 0x1FF == 0x1FF && lo + m < m {
        let yhi, ylo = mul_wide(m, POW10_128[row + 1]);
        var mhi = hi;
        let mlo = lo + yhi;
        if mlo < lo { mhi++; }
        if mhi & 0x1FF == 0x1FF && mlo + 1 == 0 && ylo + m < m { return 0.0, false; }
        hi = mhi;
        lo = mlo;
    }
    // 54 bits, the top one of hi or the one below it first, then rounded to
    // 53, half to even. A product exactly halfway is not settled here.
    let top = hi >> 63;
    var r = hi >> (top + 9);
    if top == 0 { exp2--; }
    if lo == 0 && hi & 0x1FF == 0 && r & 3 == 1 { return 0.0, false; }
    r += r & 1;
    r >>= 1;
    if r >> 53 > 0 {
        r >>= 1;
        exp2++;
    }
    guard exp2 >= 1 && exp2 < 0x7FF else { return 0.0, false; }
    return ldexp(r, (exp2 - 1075) as! i32), true;
}

// -- exact rounding

// The C library's split of a double into a fraction in [0.5, 1) and a power
// of two, and its inverse.
extern fn float_text::frexp(x: f64, e: i32&) -> f64;
extern fn float_text::ldexp(x: f64, e: i32) -> f64;

// The digits of the shortest form of x, finite and not zero, by magnitude:
// the runtime's own, what print writes, into out, which holds at least 17.
// Their count, and in `point` the power of ten they are a fraction of:
// 0.d1 d2 ... dn * 10^point.
extern fn float_text::shortest_digits(x: f64, out: u8[:], point: i64&) -> i64 = "gs_f64_digits";

// The double nearest to D * 10^e10, D the decimal digits text[from..to]
// (a point among them is passed over), given an estimate v within a few
// ulps of it. With v = m * 2^k, v steps an ulp at a time until the exact
// value lies within the halfway points to its neighbours, ties going to the
// even m. Each comparison is exact, in big integers.
fn float_text::round_exact(text: u8[:], from: i64, to: i64, e10: i64, v: f64) -> f64 {
    var digits: u32[>..] = [];
    for c in text[from..to] {
        if c != '.' { big_mul_add(digits, 10, c - '0'); }
    }
    // m below 2^53, k from -1074, the subnormals' exponent, to 971, the
    // largest finite double's.
    var m: u64 = 0;
    var k = -1074;
    if v - v != 0.0 {
        m = MAX_EXACT - 1;
        k = 971;
    } else if v > 0.0 {
        var e: i32 = 0;
        let f = frexp(v, e);
        m = (f * 9007199254740992.0) as! u64;
        k = e - 53;
        if k < -1074 {
            m >>= -1074 - k;
            k = -1074;
        }
    }
    loop {
        let up = compare_exact(digits, e10, 2 * m + 1, k - 1);
        if up > 0 || (up == 0 && m % 2 == 1) {
            m++;
            if m == MAX_EXACT { m = MAX_EXACT / 2; k++; }
            if k > 971 { return 1.0 / 0.0; }
            continue;
        }
        if m == 0 { break; }
        // Below a power of two the neighbour is half as far.
        let down = if m == MAX_EXACT / 2 && k > -1074 { compare_exact(digits, e10, 4 * m - 1, k - 2) }
                   else { compare_exact(digits, e10, 2 * m - 1, k - 1) };
        if down < 0 || (down == 0 && m % 2 == 1) {
            m--;
            if m < MAX_EXACT / 2 && k > -1074 { m = 2 * m + 1; k--; }
            continue;
        }
        break;
    }
    return ldexp(m, k as! i32);
}

// round_exact for w * 10^e10, |e10| <= 27, where the numbers it compares
// fit 128 bits: 5^27 is below 2^63.
fn float_text::round_near(w: u64, e10: i64, v: f64) -> f64 {
    let b = bits_of(v);
    let m0 = (b & 0xFFFFFFFFFFFFF) | 0x10000000000000;
    let be = ((b >> 52) & 0x7FF) as! i64;
    let k0 = be - 1075;
    var m = m0;
    var k = k0;
    loop {
        let up = compare_near(w, e10, 2 * m + 1, k - 1);
        if up > 0 || (up == 0 && m % 2 == 1) {
            m++;
            if m == MAX_EXACT { m = MAX_EXACT / 2; k++; }
            continue;
        }
        let down = if m == MAX_EXACT / 2 { compare_near(w, e10, 4 * m - 1, k - 2) }
                   else { compare_near(w, e10, 2 * m - 1, k - 1) };
        if down < 0 || (down == 0 && m % 2 == 1) {
            m--;
            if m < MAX_EXACT / 2 { m = 2 * m + 1; k--; }
            continue;
        }
        break;
    }
    return if m == m0 && k == k0 { v } else { ldexp(m, k as! i32) };
}

// w * 10^e10 against h * 2^p, as compare_exact. That is w * 5^e10 against
// h * 2^(p - e10), the power of five on whichever side keeps it whole; the
// two are within a few ulps of each other, so the one shifted left to line
// them up stays within 128 bits.
fn float_text::compare_near(w: u64, e10: i64, h: u64, p: i64) -> i64 {
    var ah: u64 = 0;
    var al = w;
    var bh: u64 = 0;
    var bl = h;
    if e10 >= 0 { ah, al = mul_wide(w, POW5[e10]); } else { bh, bl = mul_wide(h, POW5[-e10]); }
    let d = e10 - p;
    if d > 0 { ah, al = shl_wide(ah, al, d); } else if d < 0 { bh, bl = shl_wide(bh, bl, -d); }
    if ah != bh { return if ah < bh { -1 } else { 1 }; }
    if al != bl { return if al < bl { -1 } else { 1 }; }
    return 0;
}

// The 128-bit h * 2^64 + l shifted left by s, 0 < s < 128.
fn float_text::shl_wide(h: u64, l: u64, s: i64) -> u64, u64 {
    if s >= 64 { return l << (s - 64), 0; }
    return (h << s) | (l >> (64 - s)), l << s;
}

// D * 10^e10 against h * 2^p: -1, 0 or 1 as it is below, equal to or above.
fn float_text::compare_exact(digits: u32[:], e10: i64, h: u64, p: i64) -> i64 {
    var a: u32[>..] = [];
    a.append(digits);
    var b: u32[>..] = [];
    b.push(h as! u32);
    if h >> 32 > 0 { b.push((h >> 32) as! u32); }
    if e10 >= 0 { big_mul_pow5(a, e10); } else { big_mul_pow5(b, -e10); }
    if e10 >= p { big_shl(a, e10 - p); } else { big_shl(b, p - e10); }
    return big_cmp(a, b);
}

// Big integers are their base-2^32 limbs, least significant first, with no
// zero limbs on top: zero has none.

// x = x * m + a.
fn float_text::big_mul_add(x: u32[>..]&, m: u32, a: u32) {
    var carry: u64 = a;
    for &limb in x {
        let t = limb as u64 * m + carry;
        limb = t as! u32;
        carry = t >> 32;
    }
    if carry > 0 { x.push(carry as! u32); }
}

// x = x * 5^e.
fn float_text::big_mul_pow5(x: u32[>..]&, e: i64) {
    var k = e;
    while k >= 13 { big_mul_add(x, 1220703125, 0); k -= 13; }
    var m: u32 = 1;
    for i in k { m *= 5; }
    big_mul_add(x, m, 0);
}

// x = x * 2^e.
fn float_text::big_shl(x: u32[>..]&, e: i64) {
    var k = e;
    while k >= 31 { big_mul_add(x, 0x80000000, 0); k -= 31; }
    big_mul_add(x, (1 as u32) << k, 0);
}

fn float_text::big_cmp(a: u32[:], b: u32[:]) -> i64 {
    if a.len != b.len { return if a.len < b.len { -1 } else { 1 }; }
    var i = a.len;
    while i > 0 {
        i--;
        if a[i] != b[i] { return if a[i] < b[i] { -1 } else { 1 }; }
    }
    return 0;
}

// -- powers of ten

// 10^q for q from POW10_128_MIN on, each as its leading 128 bits, rounded down:
// two u64s, the high half first, the top bit set. 10^q is that times 2^(e - 127)
// for the e with 2^e <= 10^q < 2^(e + 1). Printed by scripts/pow10_table.py
// (Go's strconv and Wuffs hold the same table).
let float_text::POW10_128_MIN = -348;

const float_text::POW10_128: u64[1392] = [
    0xFA8FD5A0081C0288, 0x1732C869CD60E453, 0x9C99E58405118195, 0x0E7FBD42205C8EB4,   // 1e-348, 1e-347
    0xC3C05EE50655E1FA, 0x521FAC92A873B261, 0xF4B0769E47EB5A78, 0xE6A797B752909EF9,   // 1e-346, 1e-345
    0x98EE4A22ECF3188B, 0x9028BED2939A635C, 0xBF29DCABA82FDEAE, 0x7432EE873880FC33,   // 1e-344, 1e-343
    0xEEF453D6923BD65A, 0x113FAA2906A13B3F, 0x9558B4661B6565F8, 0x4AC7CA59A424C507,   // 1e-342, 1e-341
    0xBAAEE17FA23EBF76, 0x5D79BCF00D2DF649, 0xE95A99DF8ACE6F53, 0xF4D82C2C107973DC,   // 1e-340, 1e-339
    0x91D8A02BB6C10594, 0x79071B9B8A4BE869, 0xB64EC836A47146F9, 0x9748E2826CDEE284,   // 1e-338, 1e-337
    0xE3E27A444D8D98B7, 0xFD1B1B2308169B25, 0x8E6D8C6AB0787F72, 0xFE30F0F5E50E20F7,   // 1e-336, 1e-335
    0xB208EF855C969F4F, 0xBDBD2D335E51A935, 0xDE8B2B66B3BC4723, 0xAD2C788035E61382,   // 1e-334, 1e-333
    0x8B16FB203055AC76, 0x4C3BCB5021AFCC31, 0xADDCB9E83C6B1793, 0xDF4ABE242A1BBF3D,   // 1e-332, 1e-331
    0xD953E8624B85DD78, 0xD71D6DAD34A2AF0D, 0x87D4713D6F33AA6B, 0x8672648C40E5AD68,   // 1e-330, 1e-329
    0xA9C98D8CCB009506, 0x680EFDAF511F18C2, 0xD43BF0EFFDC0BA48, 0x0212BD1B2566DEF2,   // 1e-328, 1e-327
    0x84A57695FE98746D, 0x014BB630F7604B57, 0xA5CED43B7E3E9188, 0x419EA3BD35385E2D,   // 1e-326, 1e-325
    0xCF42894A5DCE35EA, 0x52064CAC828675B9, 0x818995CE7AA0E1B2, 0x7343EFEBD1940993,   // 1e-324, 1e-323
    0xA1EBFB4219491A1F, 0x1014EBE6C5F90BF8, 0xCA66FA129F9B60A6, 0xD41A26E077774EF6,   // 1e-322, 1e-321
    0xFD00B897478238D0, 0x8920B098955522B4, 0x9E20735E8CB16382, 0x55B46E5F5D5535B0,   // 1e-320, 1e-319
    0xC5A890362FDDBC62, 0xEB2189F734AA831D, 0xF712B443BBD52B7B, 0xA5E9EC7501D523E4,   // 1e-318, 1e-317
    0x9A6BB0AA55653B2D, 0x47B233C92125366E, 0xC1069CD4EABE89F8, 0x999EC0BB696E840A,   // 1e-316, 1e-315
    0xF148440A256E2C76, 0xC00670EA43CA250D, 0x96CD2A865764DBCA, 0x380406926A5E5728,   // 1e-314, 1e-313
    0xBC807527ED3E12BC, 0xC605083704F5ECF2, 0xEBA09271E88D976B, 0xF7864A44C633682E,   // 1e-312, 1e-311
    0x93445B8731587EA3, 0x7AB3EE6AFBE0211D, 0xB8157268FDAE9E4C, 0x5960EA05BAD82964,   // 1e-310, 1e-309
    0xE61ACF033D1A45DF, 0x6FB92487298E33BD, 0x8FD0C16206306BAB, 0xA5D3B6D479F8E056,   // 1e-308, 1e-307
    0xB3C4F1BA87BC8696, 0x8F48A4899877186C, 0xE0B62E2929ABA83C, 0x331ACDABFE94DE87,   // 1e-306, 1e-305
    0x8C71DCD9BA0B4925, 0x9FF0C08B7F1D0B14, 0xAF8E5410288E1B6F, 0x07ECF0AE5EE44DD9,   // 1e-304, 1e-303
    0xDB71E91432B1A24A, 0xC9E82CD9F69D6150, 0x892731AC9FAF056E, 0xBE311C083A225CD2,   // 1e-302, 1e-301
    0xAB70FE17C79AC6CA, 0x6DBD630A48AAF406, 0xD64D3D9DB981787D, 0x092CBBCCDAD5B108,   // 1e-300, 1e-299
    0x85F0468293F0EB4E, 0x25BBF56008C58EA5, 0xA76C582338ED2621, 0xAF2AF2B80AF6F24E,   // 1e-298, 1e-297
    0xD1476E2C07286FAA, 0x1AF5AF660DB4AEE1, 0x82CCA4DB847945CA, 0x50D98D9FC890ED4D,   // 1e-296, 1e-295
    0xA37FCE126597973C, 0xE50FF107BAB528A0, 0xCC5FC196FEFD7D0C, 0x1E53ED49A96272C8,   // 1e-294, 1e-293
    0xFF77B1FCBEBCDC4F, 0x25E8E89C13BB0F7A, 0x9FAACF3DF73609B1, 0x77B191618C54E9AC,   // 1e-292, 1e-291
    0xC795830D75038C1D, 0xD59DF5B9EF6A2417, 0xF97AE3D0D2446F25, 0x4B0573286B44AD1D,   // 1e-290, 1e-289
    0x9BECCE62836AC577, 0x4EE367F9430AEC32, 0xC2E801FB244576D5, 0x229C41F793CDA73F,   // 1e-288, 1e-287
    0xF3A20279ED56D48A, 0x6B43527578C1110F, 0x9845418C345644D6, 0x830A13896B78AAA9,   // 1e-286, 1e-285
    0xBE5691EF416BD60C, 0x23CC986BC656D553, 0xEDEC366B11C6CB8F, 0x2CBFBE86B7EC8AA8,   // 1e-284, 1e-283
    0x94B3A202EB1C3F39, 0x7BF7D71432F3D6A9, 0xB9E08A83A5E34F07, 0xDAF5CCD93FB0CC53,   // 1e-282, 1e-281
    0xE858AD248F5C22C9, 0xD1B3400F8F9CFF68, 0x91376C36D99995BE, 0x23100809B9C21FA1,   // 1e-280, 1e-279
    0xB58547448FFFFB2D, 0xABD40A0C2832A78A, 0xE2E69915B3FFF9F9, 0x16C90C8F323F516C,   // 1e-278, 1e-277
    0x8DD01FAD907FFC3B, 0xAE3DA7D97F6792E3, 0xB1442798F49FFB4A, 0x99CD11CFDF41779C,   // 1e-276, 1e-275
    0xDD95317F31C7FA1D, 0x40405643D711D583, 0x8A7D3EEF7F1CFC52, 0x482835EA666B2572,   // 1e-274, 1e-273
    0xAD1C8EAB5EE43B66, 0xDA3243650005EECF, 0xD863B256369D4A40, 0x90BED43E40076A82,   // 1e-272, 1e-271
    0x873E4F75E2224E68, 0x5A7744A6E804A291, 0xA90DE3535AAAE202, 0x711515D0A205CB36,   // 1e-270, 1e-269
    0xD3515C2831559A83, 0x0D5A5B44CA873E03, 0x8412D9991ED58091, 0xE858790AFE9486C2,   // 1e-268, 1e-267
    0xA5178FFF668AE0B6, 0x626E974DBE39A872, 0xCE5D73FF402D98E3, 0xFB0A3D212DC8128F,   // 1e-266, 1e-265
    0x80FA687F881C7F8E, 0x7CE66634BC9D0B99, 0xA139029F6A239F72, 0x1C1FFFC1EBC44E80,   // 1e-264, 1e-263
    0xC987434744AC874E, 0xA327FFB266B56220, 0xFBE9141915D7A922, 0x4BF1FF9F0062BAA8,   // 1e-262, 1e-261
    0x9D71AC8FADA6C9B5, 0x6F773FC3603DB4A9, 0xC4CE17B399107C22, 0xCB550FB4384D21D3,   // 1e-260, 1e-259
    0xF6019DA07F549B2B, 0x7E2A53A146606A48, 0x99C102844F94E0FB, 0x2EDA7444CBFC426D,   // 1e-258, 1e-257
    0xC0314325637A1939, 0xFA911155FEFB5308, 0xF03D93EEBC589F88, 0x793555AB7EBA27CA,   // 1e-256, 1e-255
    0x96267C7535B763B5, 0x4BC1558B2F3458DE, 0xBBB01B9283253CA2, 0x9EB1AAEDFB016F16,   // 1e-254, 1e-253
    0xEA9C227723EE8BCB, 0x465E15A979C1CADC, 0x92A1958A7675175F, 0x0BFACD89EC191EC9,   // 1e-252, 1e-251
    0xB749FAED14125D36, 0xCEF980EC671F667B, 0xE51C79A85916F484, 0x82B7E12780E7401A,   // 1e-250, 1e-249
    0x8F31CC0937AE58D2, 0xD1B2ECB8B0908810, 0xB2FE3F0B8599EF07, 0x861FA7E6DCB4AA15,   // 1e-248, 1e-247
    0xDFBDCECE67006AC9, 0x67A791E093E1D49A, 0x8BD6A141006042BD, 0xE0C8BB2C5C6D24E0,   // 1e-246, 1e-245
    0xAECC49914078536D, 0x58FAE9F773886E18, 0xDA7F5BF590966848, 0xAF39A475506A899E,   // 1e-244, 1e-243
    0x888F99797A5E012D, 0x6D8406C952429603, 0xAAB37FD7D8F58178, 0xC8E5087BA6D33B83,   // 1e-242, 1e-241
    0xD5605FCDCF32E1D6, 0xFB1E4A9A90880A64, 0x855C3BE0A17FCD26, 0x5CF2EEA09A55067F,   // 1e-240, 1e-239
    0xA6B34AD8C9DFC06F, 0xF42FAA48C0EA481E, 0xD0601D8EFC57B08B, 0xF13B94DAF124DA26,   // 1e-238, 1e-237
    0x823C12795DB6CE57, 0x76C53D08D6B70858, 0xA2CB1717B52481ED, 0x54768C4B0C64CA6E,   // 1e-236, 1e-235
    0xCB7DDCDDA26DA268, 0xA9942F5DCF7DFD09, 0xFE5D54150B090B02, 0xD3F93B35435D7C4C,   // 1e-234, 1e-233
    0x9EFA548D26E5A6E1, 0xC47BC5014A1A6DAF, 0xC6B8E9B0709F109A, 0x359AB6419CA1091B,   // 1e-232, 1e-231
    0xF867241C8CC6D4C0, 0xC30163D203C94B62, 0x9B407691D7FC44F8, 0x79E0DE63425DCF1D,   // 1e-230, 1e-229
    0xC21094364DFB5636, 0x985915FC12F542E4, 0xF294B943E17A2BC4, 0x3E6F5B7B17B2939D,   // 1e-228, 1e-227
    0x979CF3CA6CEC5B5A, 0xA705992CEECF9C42, 0xBD8430BD08277231, 0x50C6FF782A838353,   // 1e-226, 1e-225
    0xECE53CEC4A314EBD, 0xA4F8BF5635246428, 0x940F4613AE5ED136, 0x871B7795E136BE99,   // 1e-224, 1e-223
    0xB913179899F68584, 0x28E2557B59846E3F, 0xE757DD7EC07426E5, 0x331AEADA2FE589CF,   // 1e-222, 1e-221
    0x9096EA6F3848984F, 0x3FF0D2C85DEF7621, 0xB4BCA50B065ABE63, 0x0FED077A756B53A9,   // 1e-220, 1e-219
    0xE1EBCE4DC7F16DFB, 0xD3E8495912C62894, 0x8D3360F09CF6E4BD, 0x64712DD7ABBBD95C,   // 1e-218, 1e-217
    0xB080392CC4349DEC, 0xBD8D794D96AACFB3, 0xDCA04777F541C567, 0xECF0D7A0FC5583A0,   // 1e-216, 1e-215
    0x89E42CAAF9491B60, 0xF41686C49DB57244, 0xAC5D37D5B79B6239, 0x311C2875C522CED5,   // 1e-214, 1e-213
    0xD77485CB25823AC7, 0x7D633293366B828B, 0x86A8D39EF77164BC, 0xAE5DFF9C02033197,   // 1e-212, 1e-211
    0xA8530886B54DBDEB, 0xD9F57F830283FDFC, 0xD267CAA862A12D66, 0xD072DF63C324FD7B,   // 1e-210, 1e-209
    0x8380DEA93DA4BC60, 0x4247CB9E59F71E6D, 0xA46116538D0DEB78, 0x52D9BE85F074E608,   // 1e-208, 1e-207
    0xCD795BE870516656, 0x67902E276C921F8B, 0x806BD9714632DFF6, 0x00BA1CD8A3DB53B6,   // 1e-206, 1e-205
    0xA086CFCD97BF97F3, 0x80E8A40ECCD228A4, 0xC8A883C0FDAF7DF0, 0x6122CD128006B2CD,   // 1e-204, 1e-203
    0xFAD2A4B13D1B5D6C, 0x796B805720085F81, 0x9CC3A6EEC6311A63, 0xCBE3303674053BB0,   // 1e-202, 1e-201
    0xC3F490AA77BD60FC, 0xBEDBFC4411068A9C, 0xF4F1B4D515ACB93B, 0xEE92FB5515482D44,   // 1e-200, 1e-199
    0x991711052D8BF3C5, 0x751BDD152D4D1C4A, 0xBF5CD54678EEF0B6, 0xD262D45A78A0635D,   // 1e-198, 1e-197
    0xEF340A98172AACE4, 0x86FB897116C87C34, 0x9580869F0E7AAC0E, 0xD45D35E6AE3D4DA0,   // 1e-196, 1e-195
    0xBAE0A846D2195712, 0x8974836059CCA109, 0xE998D258869FACD7, 0x2BD1A438703FC94B,   // 1e-194, 1e-193
    0x91FF83775423CC06, 0x7B6306A34627DDCF, 0xB67F6455292CBF08, 0x1A3BC84C17B1D542,   // 1e-192, 1e-191
    0xE41F3D6A7377EECA, 0x20CABA5F1D9E4A93, 0x8E938662882AF53E, 0x547EB47B7282EE9C,   // 1e-190, 1e-189
    0xB23867FB2A35B28D, 0xE99E619A4F23AA43, 0xDEC681F9F4C31F31, 0x6405FA00E2EC94D4,   // 1e-188, 1e-187
    0x8B3C113C38F9F37E, 0xDE83BC408DD3DD04, 0xAE0B158B4738705E, 0x9624AB50B148D445,   // 1e-186, 1e-185
    0xD98DDAEE19068C76, 0x3BADD624DD9B0957, 0x87F8A8D4CFA417C9, 0xE54CA5D70A80E5D6,   // 1e-184, 1e-183
    0xA9F6D30A038D1DBC, 0x5E9FCF4CCD211F4C, 0xD47487CC8470652B, 0x7647C3200069671F,   // 1e-182, 1e-181
    0x84C8D4DFD2C63F3B, 0x29ECD9F40041E073, 0xA5FB0A17C777CF09, 0xF468107100525890,   // 1e-180, 1e-179
    0xCF79CC9DB955C2CC, 0x7182148D4066EEB4, 0x81AC1FE293D599BF, 0xC6F14CD848405530,   // 1e-178, 1e-177
    0xA21727DB38CB002F, 0xB8ADA00E5A506A7C, 0xCA9CF1D206FDC03B, 0xA6D90811F0E4851C,   // 1e-176, 1e-175
    0xFD442E4688BD304A, 0x908F4A166D1DA663, 0x9E4A9CEC15763E2E, 0x9A598E4E043287FE,   // 1e-174, 1e-173
    0xC5DD44271AD3CDBA, 0x40EFF1E1853F29FD, 0xF7549530E188C128, 0xD12BEE59E68EF47C,   // 1e-172, 1e-171
    0x9A94DD3E8CF578B9, 0x82BB74F8301958CE, 0xC13A148E3032D6E7, 0xE36A52363C1FAF01,   // 1e-170, 1e-169
    0xF18899B1BC3F8CA1, 0xDC44E6C3CB279AC1, 0x96F5600F15A7B7E5, 0x29AB103A5EF8C0B9,   // 1e-168, 1e-167
    0xBCB2B812DB11A5DE, 0x7415D448F6B6F0E7, 0xEBDF661791D60F56, 0x111B495B3464AD21,   // 1e-166, 1e-165
    0x936B9FCEBB25C995, 0xCAB10DD900BEEC34, 0xB84687C269EF3BFB, 0x3D5D514F40EEA742,   // 1e-164, 1e-163
    0xE65829B3046B0AFA, 0x0CB4A5A3112A5112, 0x8FF71A0FE2C2E6DC, 0x47F0E785EABA72AB,   // 1e-162, 1e-161
    0xB3F4E093DB73A093, 0x59ED216765690F56, 0xE0F218B8D25088B8, 0x306869C13EC3532C,   // 1e-160, 1e-159
    0x8C974F7383725573, 0x1E414218C73A13FB, 0xAFBD2350644EEACF, 0xE5D1929EF90898FA,   // 1e-158, 1e-157
    0xDBAC6C247D62A583, 0xDF45F746B74ABF39, 0x894BC396CE5DA772, 0x6B8BBA8C328EB783,   // 1e-156, 1e-155
    0xAB9EB47C81F5114F, 0x066EA92F3F326564, 0xD686619BA27255A2, 0xC80A537B0EFEFEBD,   // 1e-154, 1e-153
    0x8613FD0145877585, 0xBD06742CE95F5F36, 0xA798FC4196E952E7, 0x2C48113823B73704,   // 1e-152, 1e-151
    0xD17F3B51FCA3A7A0, 0xF75A15862CA504C5, 0x82EF85133DE648C4, 0x9A984D73DBE722FB,   // 1e-150, 1e-149
    0xA3AB66580D5FDAF5, 0xC13E60D0D2E0EBBA, 0xCC963FEE10B7D1B3, 0x318DF905079926A8,   // 1e-148, 1e-147
    0xFFBBCFE994E5C61F, 0xFDF17746497F7052, 0x9FD561F1FD0F9BD3, 0xFEB6EA8BEDEFA633,   // 1e-146, 1e-145
    0xC7CABA6E7C5382C8, 0xFE64A52EE96B8FC0, 0xF9BD690A1B68637B, 0x3DFDCE7AA3C673B0,   // 1e-144, 1e-143
    0x9C1661A651213E2D, 0x06BEA10CA65C084E, 0xC31BFA0FE5698DB8, 0x486E494FCFF30A62,   // 1e-142, 1e-141
    0xF3E2F893DEC3F126, 0x5A89DBA3C3EFCCFA, 0x986DDB5C6B3A76B7, 0xF89629465A75E01C,   // 1e-140, 1e-139
    0xBE89523386091465, 0xF6BBB397F1135823, 0xEE2BA6C0678B597F, 0x746AA07DED582E2C,   // 1e-138, 1e-137
    0x94DB483840B717EF, 0xA8C2A44EB4571CDC, 0xBA121A4650E4DDEB, 0x92F34D62616CE413,   // 1e-136, 1e-135
    0xE896A0D7E51E1566, 0x77B020BAF9C81D17, 0x915E2486EF32CD60, 0x0ACE1474DC1D122E,   // 1e-134, 1e-133
    0xB5B5ADA8AAFF80B8, 0x0D819992132456BA, 0xE3231912D5BF60E6, 0x10E1FFF697ED6C69,   // 1e-132, 1e-131
    0x8DF5EFABC5979C8F, 0xCA8D3FFA1EF463C1, 0xB1736B96B6FD83B3, 0xBD308FF8A6B17CB2,   // 1e-130, 1e-129
    0xDDD0467C64BCE4A0, 0xAC7CB3F6D05DDBDE, 0x8AA22C0DBEF60EE4, 0x6BCDF07A423AA96B,   // 1e-128, 1e-127
    0xAD4AB7112EB3929D, 0x86C16C98D2C953C6, 0xD89D64D57A607744, 0xE871C7BF077BA8B7,   // 1e-126, 1e-125
    0x87625F056C7C4A8B, 0x11471CD764AD4972, 0xA93AF6C6C79B5D2D, 0xD598E40D3DD89BCF,   // 1e-124, 1e-123
    0xD389B47879823479, 0x4AFF1D108D4EC2C3, 0x843610CB4BF160CB, 0xCEDF722A585139BA,   // 1e-122, 1e-121
    0xA54394FE1EEDB8FE, 0xC2974EB4EE658828, 0xCE947A3DA6A9273E, 0x733D226229FEEA32,   // 1e-120, 1e-119
    0x811CCC668829B887, 0x0806357D5A3F525F, 0xA163FF802A3426A8, 0xCA07C2DCB0CF26F7,   // 1e-118, 1e-117
    0xC9BCFF6034C13052, 0xFC89B393DD02F0B5, 0xFC2C3F3841F17C67, 0xBBAC2078D443ACE2,   // 1e-116, 1e-115
    0x9D9BA7832936EDC0, 0xD54B944B84AA4C0D, 0xC5029163F384A931, 0x0A9E795E65D4DF11,   // 1e-114, 1e-113
    0xF64335BCF065D37D, 0x4D4617B5FF4A16D5, 0x99EA0196163FA42E, 0x504BCED1BF8E4E45,   // 1e-112, 1e-111
    0xC06481FB9BCF8D39, 0xE45EC2862F71E1D6, 0xF07DA27A82C37088, 0x5D767327BB4E5A4C,   // 1e-110, 1e-109
    0x964E858C91BA2655, 0x3A6A07F8D510F86F, 0xBBE226EFB628AFEA, 0x890489F70A55368B,   // 1e-108, 1e-107
    0xEADAB0ABA3B2DBE5, 0x2B45AC74CCEA842E, 0x92C8AE6B464FC96F, 0x3B0B8BC90012929D,   // 1e-106, 1e-105
    0xB77ADA0617E3BBCB, 0x09CE6EBB40173744, 0xE55990879DDCAABD, 0xCC420A6A101D0515,   // 1e-104, 1e-103
    0x8F57FA54C2A9EAB6, 0x9FA946824A12232D, 0xB32DF8E9F3546564, 0x47939822DC96ABF9,   // 1e-102, 1e-101
    0xDFF9772470297EBD, 0x59787E2B93BC56F7, 0x8BFBEA76C619EF36, 0x57EB4EDB3C55B65A,   // 1e-100, 1e-99
    0xAEFAE51477A06B03, 0xEDE622920B6B23F1, 0xDAB99E59958885C4, 0xE95FAB368E45ECED,   // 1e-98, 1e-97
    0x88B402F7FD75539B, 0x11DBCB0218EBB414, 0xAAE103B5FCD2A881, 0xD652BDC29F26A119,   // 1e-96, 1e-95
    0xD59944A37C0752A2, 0x4BE76D3346F0495F, 0x857FCAE62D8493A5, 0x6F70A4400C562DDB,   // 1e-94, 1e-93
    0xA6DFBD9FB8E5B88E, 0xCB4CCD500F6BB952, 0xD097AD07A71F26B2, 0x7E2000A41346A7A7,   // 1e-92, 1e-91
    0x825ECC24C873782F, 0x8ED400668C0C28C8, 0xA2F67F2DFA90563B, 0x728900802F0F32FA,   // 1e-90, 1e-89
    0xCBB41EF979346BCA, 0x4F2B40A03AD2FFB9, 0xFEA126B7D78186BC, 0xE2F610C84987BFA8,   // 1e-88, 1e-87
    0x9F24B832E6B0F436, 0x0DD9CA7D2DF4D7C9, 0xC6EDE63FA05D3143, 0x91503D1C79720DBB,   // 1e-86, 1e-85
    0xF8A95FCF88747D94, 0x75A44C6397CE912A, 0x9B69DBE1B548CE7C, 0xC986AFBE3EE11ABA,   // 1e-84, 1e-83
    0xC24452DA229B021B, 0xFBE85BADCE996168, 0xF2D56790AB41C2A2, 0xFAE27299423FB9C3,   // 1e-82, 1e-81
    0x97C560BA6B0919A5, 0xDCCD879FC967D41A, 0xBDB6B8E905CB600F, 0x5400E987BBC1C920,   // 1e-80, 1e-79
    0xED246723473E3813, 0x290123E9AAB23B68, 0x9436C0760C86E30B, 0xF9A0B6720AAF6521,   // 1e-78, 1e-77
    0xB94470938FA89BCE, 0xF808E40E8D5B3E69, 0xE7958CB87392C2C2, 0xB60B1D1230B20E04,   // 1e-76, 1e-75
    0x90BD77F3483BB9B9, 0xB1C6F22B5E6F48C2, 0xB4ECD5F01A4AA828, 0x1E38AEB6360B1AF3,   // 1e-74, 1e-73
    0xE2280B6C20DD5232, 0x25C6DA63C38DE1B0, 0x8D590723948A535F, 0x579C487E5A38AD0E,   // 1e-72, 1e-71
    0xB0AF48EC79ACE837, 0x2D835A9DF0C6D851, 0xDCDB1B2798182244, 0xF8E431456CF88E65,   // 1e-70, 1e-69
    0x8A08F0F8BF0F156B, 0x1B8E9ECB641B58FF, 0xAC8B2D36EED2DAC5, 0xE272467E3D222F3F,   // 1e-68, 1e-67
    0xD7ADF884AA879177, 0x5B0ED81DCC6ABB0F, 0x86CCBB52EA94BAEA, 0x98E947129FC2B4E9,   // 1e-66, 1e-65
    0xA87FEA27A539E9A5, 0x3F2398D747B36224, 0xD29FE4B18E88640E, 0x8EEC7F0D19A03AAD,   // 1e-64, 1e-63
    0x83A3EEEEF9153E89, 0x1953CF68300424AC, 0xA48CEAAAB75A8E2B, 0x5FA8C3423C052DD7,   // 1e-62, 1e-61
    0xCDB02555653131B6, 0x3792F412CB06794D, 0x808E17555F3EBF11, 0xE2BBD88BBEE40BD0,   // 1e-60, 1e-59
    0xA0B19D2AB70E6ED6, 0x5B6ACEAEAE9D0EC4, 0xC8DE047564D20A8B, 0xF245825A5A445275,   // 1e-58, 1e-57
    0xFB158592BE068D2E, 0xEED6E2F0F0D56712, 0x9CED737BB6C4183D, 0x55464DD69685606B,   // 1e-56, 1e-55
    0xC428D05AA4751E4C, 0xAA97E14C3C26B886, 0xF53304714D9265DF, 0xD53DD99F4B3066A8,   // 1e-54, 1e-53
    0x993FE2C6D07B7FAB, 0xE546A8038EFE4029, 0xBF8FDB78849A5F96, 0xDE98520472BDD033,   // 1e-52, 1e-51
    0xEF73D256A5C0F77C, 0x963E66858F6D4440, 0x95A8637627989AAD, 0xDDE7001379A44AA8,   // 1e-50, 1e-49
    0xBB127C53B17EC159, 0x5560C018580D5D52, 0xE9D71B689DDE71AF, 0xAAB8F01E6E10B4A6,   // 1e-48, 1e-47
    0x9226712162AB070D, 0xCAB3961304CA70E8, 0xB6B00D69BB55C8D1, 0x3D607B97C5FD0D22,   // 1e-46, 1e-45
    0xE45C10C42A2B3B05, 0x8CB89A7DB77C506A, 0x8EB98A7A9A5B04E3, 0x77F3608E92ADB242,   // 1e-44, 1e-43
    0xB267ED1940F1C61C, 0x55F038B237591ED3, 0xDF01E85F912E37A3, 0x6B6C46DEC52F6688,   // 1e-42, 1e-41
    0x8B61313BBABCE2C6, 0x2323AC4B3B3DA015, 0xAE397D8AA96C1B77, 0xABEC975E0A0D081A,   // 1e-40, 1e-39
    0xD9C7DCED53C72255, 0x96E7BD358C904A21, 0x881CEA14545C7575, 0x7E50D64177DA2E54,   // 1e-38, 1e-37
    0xAA242499697392D2, 0xDDE50BD1D5D0B9E9, 0xD4AD2DBFC3D07787, 0x955E4EC64B44E864,   // 1e-36, 1e-35
    0x84EC3C97DA624AB4, 0xBD5AF13BEF0B113E, 0xA6274BBDD0FADD61, 0xECB1AD8AEACDD58E,   // 1e-34, 1e-33
    0xCFB11EAD453994BA, 0x67DE18EDA5814AF2, 0x81CEB32C4B43FCF4, 0x80EACF948770CED7,   // 1e-32, 1e-31
    0xA2425FF75E14FC31, 0xA1258379A94D028D, 0xCAD2F7F5359A3B3E, 0x096EE45813A04330,   // 1e-30, 1e-29
    0xFD87B5F28300CA0D, 0x8BCA9D6E188853FC, 0x9E74D1B791E07E48, 0x775EA264CF55347D,   // 1e-28, 1e-27
    0xC612062576589DDA, 0x95364AFE032A819D, 0xF79687AED3EEC551, 0x3A83DDBD83F52204,   // 1e-26, 1e-25
    0x9ABE14CD44753B52, 0xC4926A9672793542, 0xC16D9A0095928A27, 0x75B7053C0F178293,   // 1e-24, 1e-23
    0xF1C90080BAF72CB1, 0x5324C68B12DD6338, 0x971DA05074DA7BEE, 0xD3F6FC16EBCA5E03,   // 1e-22, 1e-21
    0xBCE5086492111AEA, 0x88F4BB1CA6BCF584, 0xEC1E4A7DB69561A5, 0x2B31E9E3D06C32E5,   // 1e-20, 1e-19
    0x9392EE8E921D5D07, 0x3AFF322E62439FCF, 0xB877AA3236A4B449, 0x09BEFEB9FAD487C2,   // 1e-18, 1e-17
    0xE69594BEC44DE15B, 0x4C2EBE687989A9B3, 0x901D7CF73AB0ACD9, 0x0F9D37014BF60A10,   // 1e-16, 1e-15
    0xB424DC35095CD80F, 0x538484C19EF38C94, 0xE12E13424BB40E13, 0x2865A5F206B06FB9,   // 1e-14, 1e-13
    0x8CBCCC096F5088CB, 0xF93F87B7442E45D3, 0xAFEBFF0BCB24AAFE, 0xF78F69A51539D748,   // 1e-12, 1e-11
    0xDBE6FECEBDEDD5BE, 0xB573440E5A884D1B, 0x89705F4136B4A597, 0x31680A88F8953030,   // 1e-10, 1e-9
    0xABCC77118461CEFC, 0xFDC20D2B36BA7C3D, 0xD6BF94D5E57A42BC, 0x3D32907604691B4C,   // 1e-8, 1e-7
    0x8637BD05AF6C69B5, 0xA63F9A49C2C1B10F, 0xA7C5AC471B478423, 0x0FCF80DC33721D53,   // 1e-6, 1e-5
    0xD1B71758E219652B, 0xD3C36113404EA4A8, 0x83126E978D4FDF3B, 0x645A1CAC083126E9,   // 1e-4, 1e-3
    0xA3D70A3D70A3D70A, 0x3D70A3D70A3D70A3, 0xCCCCCCCCCCCCCCCC, 0xCCCCCCCCCCCCCCCC,   // 1e-2, 1e-1
    0x8000000000000000, 0x0000000000000000, 0xA000000000000000, 0x0000000000000000,   // 1e0, 1e1
    0xC800000000000000, 0x0000000000000000, 0xFA00000000000000, 0x0000000000000000,   // 1e2, 1e3
    0x9C40000000000000, 0x0000000000000000, 0xC350000000000000, 0x0000000000000000,   // 1e4, 1e5
    0xF424000000000000, 0x0000000000000000, 0x9896800000000000, 0x0000000000000000,   // 1e6, 1e7
    0xBEBC200000000000, 0x0000000000000000, 0xEE6B280000000000, 0x0000000000000000,   // 1e8, 1e9
    0x9502F90000000000, 0x0000000000000000, 0xBA43B74000000000, 0x0000000000000000,   // 1e10, 1e11
    0xE8D4A51000000000, 0x0000000000000000, 0x9184E72A00000000, 0x0000000000000000,   // 1e12, 1e13
    0xB5E620F480000000, 0x0000000000000000, 0xE35FA931A0000000, 0x0000000000000000,   // 1e14, 1e15
    0x8E1BC9BF04000000, 0x0000000000000000, 0xB1A2BC2EC5000000, 0x0000000000000000,   // 1e16, 1e17
    0xDE0B6B3A76400000, 0x0000000000000000, 0x8AC7230489E80000, 0x0000000000000000,   // 1e18, 1e19
    0xAD78EBC5AC620000, 0x0000000000000000, 0xD8D726B7177A8000, 0x0000000000000000,   // 1e20, 1e21
    0x878678326EAC9000, 0x0000000000000000, 0xA968163F0A57B400, 0x0000000000000000,   // 1e22, 1e23
    0xD3C21BCECCEDA100, 0x0000000000000000, 0x84595161401484A0, 0x0000000000000000,   // 1e24, 1e25
    0xA56FA5B99019A5C8, 0x0000000000000000, 0xCECB8F27F4200F3A, 0x0000000000000000,   // 1e26, 1e27
    0x813F3978F8940984, 0x4000000000000000, 0xA18F07D736B90BE5, 0x5000000000000000,   // 1e28, 1e29
    0xC9F2C9CD04674EDE, 0xA400000000000000, 0xFC6F7C4045812296, 0x4D00000000000000,   // 1e30, 1e31
    0x9DC5ADA82B70B59D, 0xF020000000000000, 0xC5371912364CE305, 0x6C28000000000000,   // 1e32, 1e33
    0xF684DF56C3E01BC6, 0xC732000000000000, 0x9A130B963A6C115C, 0x3C7F400000000000,   // 1e34, 1e35
    0xC097CE7BC90715B3, 0x4B9F100000000000, 0xF0BDC21ABB48DB20, 0x1E86D40000000000,   // 1e36, 1e37
    0x96769950B50D88F4, 0x1314448000000000, 0xBC143FA4E250EB31, 0x17D955A000000000,   // 1e38, 1e39
    0xEB194F8E1AE525FD, 0x5DCFAB0800000000, 0x92EFD1B8D0CF37BE, 0x5AA1CAE500000000,   // 1e40, 1e41
    0xB7ABC627050305AD, 0xF14A3D9E40000000, 0xE596B7B0C643C719, 0x6D9CCD05D0000000,   // 1e42, 1e43
    0x8F7E32CE7BEA5C6F, 0xE4820023A2000000, 0xB35DBF821AE4F38B, 0xDDA2802C8A800000,   // 1e44, 1e45
    0xE0352F62A19E306E, 0xD50B2037AD200000, 0x8C213D9DA502DE45, 0x4526F422CC340000,   // 1e46, 1e47
    0xAF298D050E4395D6, 0x9670B12B7F410000, 0xDAF3F04651D47B4C, 0x3C0CDD765F114000,   // 1e48, 1e49
    0x88D8762BF324CD0F, 0xA5880A69FB6AC800, 0xAB0E93B6EFEE0053, 0x8EEA0D047A457A00,   // 1e50, 1e51
    0xD5D238A4ABE98068, 0x72A4904598D6D880, 0x85A36366EB71F041, 0x47A6DA2B7F864750,   // 1e52, 1e53
    0xA70C3C40A64E6C51, 0x999090B65F67D924, 0xD0CF4B50CFE20765, 0xFFF4B4E3F741CF6D,   // 1e54, 1e55
    0x82818F1281ED449F, 0xBFF8F10E7A8921A4, 0xA321F2D7226895C7, 0xAFF72D52192B6A0D,   // 1e56, 1e57
    0xCBEA6F8CEB02BB39, 0x9BF4F8A69F764490, 0xFEE50B7025C36A08, 0x02F236D04753D5B4,   // 1e58, 1e59
    0x9F4F2726179A2245, 0x01D762422C946590, 0xC722F0EF9D80AAD6, 0x424D3AD2B7B97EF5,   // 1e60, 1e61
    0xF8EBAD2B84E0D58B, 0xD2E0898765A7DEB2, 0x9B934C3B330C8577, 0x63CC55F49F88EB2F,   // 1e62, 1e63
    0xC2781F49FFCFA6D5, 0x3CBF6B71C76B25FB, 0xF316271C7FC3908A, 0x8BEF464E3945EF7A,   // 1e64, 1e65
    0x97EDD871CFDA3A56, 0x97758BF0E3CBB5AC, 0xBDE94E8E43D0C8EC, 0x3D52EEED1CBEA317,   // 1e66, 1e67
    0xED63A231D4C4FB27, 0x4CA7AAA863EE4BDD, 0x945E455F24FB1CF8, 0x8FE8CAA93E74EF6A,   // 1e68, 1e69
    0xB975D6B6EE39E436, 0xB3E2FD538E122B44, 0xE7D34C64A9C85D44, 0x60DBBCA87196B616,   // 1e70, 1e71
    0x90E40FBEEA1D3A4A, 0xBC8955E946FE31CD, 0xB51D13AEA4A488DD, 0x6BABAB6398BDBE41,   // 1e72, 1e73
    0xE264589A4DCDAB14, 0xC696963C7EED2DD1, 0x8D7EB76070A08AEC, 0xFC1E1DE5CF543CA2,   // 1e74, 1e75
    0xB0DE65388CC8ADA8, 0x3B25A55F43294BCB, 0xDD15FE86AFFAD912, 0x49EF0EB713F39EBE,   // 1e76, 1e77
    0x8A2DBF142DFCC7AB, 0x6E3569326C784337, 0xACB92ED9397BF996, 0x49C2C37F07965404,   // 1e78, 1e79
    0xD7E77A8F87DAF7FB, 0xDC33745EC97BE906, 0x86F0AC99B4E8DAFD, 0x69A028BB3DED71A3,   // 1e80, 1e81
    0xA8ACD7C0222311BC, 0xC40832EA0D68CE0C, 0xD2D80DB02AABD62B, 0xF50A3FA490C30190,   // 1e82, 1e83
    0x83C7088E1AAB65DB, 0x792667C6DA79E0FA, 0xA4B8CAB1A1563F52, 0x577001B891185938,   // 1e84, 1e85
    0xCDE6FD5E09ABCF26, 0xED4C0226B55E6F86, 0x80B05E5AC60B6178, 0x544F8158315B05B4,   // 1e86, 1e87
    0xA0DC75F1778E39D6, 0x696361AE3DB1C721, 0xC913936DD571C84C, 0x03BC3A19CD1E38E9,   // 1e88, 1e89
    0xFB5878494ACE3A5F, 0x04AB48A04065C723, 0x9D174B2DCEC0E47B, 0x62EB0D64283F9C76,   // 1e90, 1e91
    0xC45D1DF942711D9A, 0x3BA5D0BD324F8394, 0xF5746577930D6500, 0xCA8F44EC7EE36479,   // 1e92, 1e93
    0x9968BF6ABBE85F20, 0x7E998B13CF4E1ECB, 0xBFC2EF456AE276E8, 0x9E3FEDD8C321A67E,   // 1e94, 1e95
    0xEFB3AB16C59B14A2, 0xC5CFE94EF3EA101E, 0x95D04AEE3B80ECE5, 0xBBA1F1D158724A12,   // 1e96, 1e97
    0xBB445DA9CA61281F, 0x2A8A6E45AE8EDC97, 0xEA1575143CF97226, 0xF52D09D71A3293BD,   // 1e98, 1e99
    0x924D692CA61BE758, 0x593C2626705F9C56, 0xB6E0C377CFA2E12E, 0x6F8B2FB00C77836C,   // 1e100, 1e101
    0xE498F455C38B997A, 0x0B6DFB9C0F956447, 0x8EDF98B59A373FEC, 0x4724BD4189BD5EAC,   // 1e102, 1e103
    0xB2977EE300C50FE7, 0x58EDEC91EC2CB657, 0xDF3D5E9BC0F653E1, 0x2F2967B66737E3ED,   // 1e104, 1e105
    0x8B865B215899F46C, 0xBD79E0D20082EE74, 0xAE67F1E9AEC07187, 0xECD8590680A3AA11,   // 1e106, 1e107
    0xDA01EE641A708DE9, 0xE80E6F4820CC9495, 0x884134FE908658B2, 0x3109058D147FDCDD,   // 1e108, 1e109
    0xAA51823E34A7EEDE, 0xBD4B46F0599FD415, 0xD4E5E2CDC1D1EA96, 0x6C9E18AC7007C91A,   // 1e110, 1e111
    0x850FADC09923329E, 0x03E2CF6BC604DDB0, 0xA6539930BF6BFF45, 0x84DB8346B786151C,   // 1e112, 1e113
    0xCFE87F7CEF46FF16, 0xE612641865679A63, 0x81F14FAE158C5F6E, 0x4FCB7E8F3F60C07E,   // 1e114, 1e115
    0xA26DA3999AEF7749, 0xE3BE5E330F38F09D, 0xCB090C8001AB551C, 0x5CADF5BFD3072CC5,   // 1e116, 1e117
    0xFDCB4FA002162A63, 0x73D9732FC7C8F7F6, 0x9E9F11C4014DDA7E, 0x2867E7FDDCDD9AFA,   // 1e118, 1e119
    0xC646D63501A1511D, 0xB281E1FD541501B8, 0xF7D88BC24209A565, 0x1F225A7CA91A4226,   // 1e120, 1e121
    0x9AE757596946075F, 0x3375788DE9B06958, 0xC1A12D2FC3978937, 0x0052D6B1641C83AE,   // 1e122, 1e123
    0xF209787BB47D6B84, 0xC0678C5DBD23A49A, 0x9745EB4D50CE6332, 0xF840B7BA963646E0,   // 1e124, 1e125
    0xBD176620A501FBFF, 0xB650E5A93BC3D898, 0xEC5D3FA8CE427AFF, 0xA3E51F138AB4CEBE,   // 1e126, 1e127
    0x93BA47C980E98CDF, 0xC66F336C36B10137, 0xB8A8D9BBE123F017, 0xB80B0047445D4184,   // 1e128, 1e129
    0xE6D3102AD96CEC1D, 0xA60DC059157491E5, 0x9043EA1AC7E41392, 0x87C89837AD68DB2F,   // 1e130, 1e131
    0xB454E4A179DD1877, 0x29BABE4598C311FB, 0xE16A1DC9D8545E94, 0xF4296DD6FEF3D67A,   // 1e132, 1e133
    0x8CE2529E2734BB1D, 0x1899E4A65F58660C, 0xB01AE745B101E9E4, 0x5EC05DCFF72E7F8F,   // 1e134, 1e135
    0xDC21A1171D42645D, 0x76707543F4FA1F73, 0x899504AE72497EBA, 0x6A06494A791C53A8,   // 1e136, 1e137
    0xABFA45DA0EDBDE69, 0x0487DB9D17636892, 0xD6F8D7509292D603, 0x45A9D2845D3C42B6,   // 1e138, 1e139
    0x865B86925B9BC5C2, 0x0B8A2392BA45A9B2, 0xA7F26836F282B732, 0x8E6CAC7768D7141E,   // 1e140, 1e141
    0xD1EF0244AF2364FF, 0x3207D795430CD926, 0x8335616AED761F1F, 0x7F44E6BD49E807B8,   // 1e142, 1e143
    0xA402B9C5A8D3A6E7, 0x5F16206C9C6209A6, 0xCD036837130890A1, 0x36DBA887C37A8C0F,   // 1e144, 1e145
    0x802221226BE55A64, 0xC2494954DA2C9789, 0xA02AA96B06DEB0FD, 0xF2DB9BAA10B7BD6C,   // 1e146, 1e147
    0xC83553C5C8965D3D, 0x6F92829494E5ACC7, 0xFA42A8B73ABBF48C, 0xCB772339BA1F17F9,   // 1e148, 1e149
    0x9C69A97284B578D7, 0xFF2A760414536EFB, 0xC38413CF25E2D70D, 0xFEF5138519684ABA,   // 1e150, 1e151
    0xF46518C2EF5B8CD1, 0x7EB258665FC25D69, 0x98BF2F79D5993802, 0xEF2F773FFBD97A61,   // 1e152, 1e153
    0xBEEEFB584AFF8603, 0xAAFB550FFACFD8FA, 0xEEAABA2E5DBF6784, 0x95BA2A53F983CF38,   // 1e154, 1e155
    0x952AB45CFA97A0B2, 0xDD945A747BF26183, 0xBA756174393D88DF, 0x94F971119AEEF9E4,   // 1e156, 1e157
    0xE912B9D1478CEB17, 0x7A37CD5601AAB85D, 0x91ABB422CCB812EE, 0xAC62E055C10AB33A,   // 1e158, 1e159
    0xB616A12B7FE617AA, 0x577B986B314D6009, 0xE39C49765FDF9D94, 0xED5A7E85FDA0B80B,   // 1e160, 1e161
    0x8E41ADE9FBEBC27D, 0x14588F13BE847307, 0xB1D219647AE6B31C, 0x596EB2D8AE258FC8,   // 1e162, 1e163
    0xDE469FBD99A05FE3, 0x6FCA5F8ED9AEF3BB, 0x8AEC23D680043BEE, 0x25DE7BB9480D5854,   // 1e164, 1e165
    0xADA72CCC20054AE9, 0xAF561AA79A10AE6A, 0xD910F7FF28069DA4, 0x1B2BA1518094DA04,   // 1e166, 1e167
    0x87AA9AFF79042286, 0x90FB44D2F05D0842, 0xA99541BF57452B28, 0x353A1607AC744A53,   // 1e168, 1e169
    0xD3FA922F2D1675F2, 0x42889B8997915CE8, 0x847C9B5D7C2E09B7, 0x69956135FEBADA11,   // 1e170, 1e171
    0xA59BC234DB398C25, 0x43FAB9837E699095, 0xCF02B2C21207EF2E, 0x94F967E45E03F4BB,   // 1e172, 1e173
    0x8161AFB94B44F57D, 0x1D1BE0EEBAC278F5, 0xA1BA1BA79E1632DC, 0x6462D92A69731732,   // 1e174, 1e175
    0xCA28A291859BBF93, 0x7D7B8F7503CFDCFE, 0xFCB2CB35E702AF78, 0x5CDA735244C3D43E,   // 1e176, 1e177
    0x9DEFBF01B061ADAB, 0x3A0888136AFA64A7, 0xC56BAEC21C7A1916, 0x088AAA1845B8FDD0,   // 1e178, 1e179
    0xF6C69A72A3989F5B, 0x8AAD549E57273D45, 0x9A3C2087A63F6399, 0x36AC54E2F678864B,   // 1e180, 1e181
    0xC0CB28A98FCF3C7F, 0x84576A1BB416A7DD, 0xF0FDF2D3F3C30B9F, 0x656D44A2A11C51D5,   // 1e182, 1e183
    0x969EB7C47859E743, 0x9F644AE5A4B1B325, 0xBC4665B596706114, 0x873D5D9F0DDE1FEE,   // 1e184, 1e185
    0xEB57FF22FC0C7959, 0xA90CB506D155A7EA, 0x9316FF75DD87CBD8, 0x09A7F12442D588F2,   // 1e186, 1e187
    0xB7DCBF5354E9BECE, 0x0C11ED6D538AEB2F, 0xE5D3EF282A242E81, 0x8F1668C8A86DA5FA,   // 1e188, 1e189
    0x8FA475791A569D10, 0xF96E017D694487BC, 0xB38D92D760EC4455, 0x37C981DCC395A9AC,   // 1e190, 1e191
    0xE070F78D3927556A, 0x85BBE253F47B1417, 0x8C469AB843B89562, 0x93956D7478CCEC8E,   // 1e192, 1e193
    0xAF58416654A6BABB, 0x387AC8D1970027B2, 0xDB2E51BFE9D0696A, 0x06997B05FCC0319E,   // 1e194, 1e195
    0x88FCF317F22241E2, 0x441FECE3BDF81F03, 0xAB3C2FDDEEAAD25A, 0xD527E81CAD7626C3,   // 1e196, 1e197
    0xD60B3BD56A5586F1, 0x8A71E223D8D3B074, 0x85C7056562757456, 0xF6872D5667844E49,   // 1e198, 1e199
    0xA738C6BEBB12D16C, 0xB428F8AC016561DB, 0xD106F86E69D785C7, 0xE13336D701BEBA52,   // 1e200, 1e201
    0x82A45B450226B39C, 0xECC0024661173473, 0xA34D721642B06084, 0x27F002D7F95D0190,   // 1e202, 1e203
    0xCC20CE9BD35C78A5, 0x31EC038DF7B441F4, 0xFF290242C83396CE, 0x7E67047175A15271,   // 1e204, 1e205
    0x9F79A169BD203E41, 0x0F0062C6E984D386, 0xC75809C42C684DD1, 0x52C07B78A3E60868,   // 1e206, 1e207
    0xF92E0C3537826145, 0xA7709A56CCDF8A82, 0x9BBCC7A142B17CCB, 0x88A66076400BB691,   // 1e208, 1e209
    0xC2ABF989935DDBFE, 0x6ACFF893D00EA435, 0xF356F7EBF83552FE, 0x0583F6B8C4124D43,   // 1e210, 1e211
    0x98165AF37B2153DE, 0xC3727A337A8B704A, 0xBE1BF1B059E9A8D6, 0x744F18C0592E4C5C,   // 1e212, 1e213
    0xEDA2EE1C7064130C, 0x1162DEF06F79DF73, 0x9485D4D1C63E8BE7, 0x8ADDCB5645AC2BA8,   // 1e214, 1e215
    0xB9A74A0637CE2EE1, 0x6D953E2BD7173692, 0xE8111C87C5C1BA99, 0xC8FA8DB6CCDD0437,   // 1e216, 1e217
    0x910AB1D4DB9914A0, 0x1D9C9892400A22A2, 0xB54D5E4A127F59C8, 0x2503BEB6D00CAB4B,   // 1e218, 1e219
    0xE2A0B5DC971F303A, 0x2E44AE64840FD61D, 0x8DA471A9DE737E24, 0x5CEAECFED289E5D2,   // 1e220, 1e221
    0xB10D8E1456105DAD, 0x7425A83E872C5F47, 0xDD50F1996B947518, 0xD12F124E28F77719,   // 1e222, 1e223
    0x8A5296FFE33CC92F, 0x82BD6B70D99AAA6F, 0xACE73CBFDC0BFB7B, 0x636CC64D1001550B,   // 1e224, 1e225
    0xD8210BEFD30EFA5A, 0x3C47F7E05401AA4E, 0x8714A775E3E95C78, 0x65ACFAEC34810A71,   // 1e226, 1e227
    0xA8D9D1535CE3B396, 0x7F1839A741A14D0D, 0xD31045A8341CA07C, 0x1EDE48111209A050,   // 1e228, 1e229
    0x83EA2B892091E44D, 0x934AED0AAB460432, 0xA4E4B66B68B65D60, 0xF81DA84D5617853F,   // 1e230, 1e231
    0xCE1DE40642E3F4B9, 0x36251260AB9D668E, 0x80D2AE83E9CE78F3, 0xC1D72B7C6B426019,   // 1e232, 1e233
    0xA1075A24E4421730, 0xB24CF65B8612F81F, 0xC94930AE1D529CFC, 0xDEE033F26797B627,   // 1e234, 1e235
    0xFB9B7CD9A4A7443C, 0x169840EF017DA3B1, 0x9D412E0806E88AA5, 0x8E1F289560EE864E,   // 1e236, 1e237
    0xC491798A08A2AD4E, 0xF1A6F2BAB92A27E2, 0xF5B5D7EC8ACB58A2, 0xAE10AF696774B1DB,   // 1e238, 1e239
    0x9991A6F3D6BF1765, 0xACCA6DA1E0A8EF29, 0xBFF610B0CC6EDD3F, 0x17FD090A58D32AF3,   // 1e240, 1e241
    0xEFF394DCFF8A948E, 0xDDFC4B4CEF07F5B0, 0x95F83D0A1FB69CD9, 0x4ABDAF101564F98E,   // 1e242, 1e243
    0xBB764C4CA7A4440F, 0x9D6D1AD41ABE37F1, 0xEA53DF5FD18D5513, 0x84C86189216DC5ED,   // 1e244, 1e245
    0x92746B9BE2F8552C, 0x32FD3CF5B4E49BB4, 0xB7118682DBB66A77, 0x3FBC8C33221DC2A1,   // 1e246, 1e247
    0xE4D5E82392A40515, 0x0FABAF3FEAA5334A, 0x8F05B1163BA6832D, 0x29CB4D87F2A7400E,   // 1e248, 1e249
    0xB2C71D5BCA9023F8, 0x743E20E9EF511012, 0xDF78E4B2BD342CF6, 0x914DA9246B255416,   // 1e250, 1e251
    0x8BAB8EEFB6409C1A, 0x1AD089B6C2F7548E, 0xAE9672ABA3D0C320, 0xA184AC2473B529B1,   // 1e252, 1e253
    0xDA3C0F568CC4F3E8, 0xC9E5D72D90A2741E, 0x8865899617FB1871, 0x7E2FA67C7A658892,   // 1e254, 1e255
    0xAA7EEBFB9DF9DE8D, 0xDDBB901B98FEEAB7, 0xD51EA6FA85785631, 0x552A74227F3EA565,   // 1e256, 1e257
    0x8533285C936B35DE, 0xD53A88958F87275F, 0xA67FF273B8460356, 0x8A892ABAF368F137,   // 1e258, 1e259
    0xD01FEF10A657842C, 0x2D2B7569B0432D85, 0x8213F56A67F6B29B, 0x9C3B29620E29FC73,   // 1e260, 1e261
    0xA298F2C501F45F42, 0x8349F3BA91B47B8F, 0xCB3F2F7642717713, 0x241C70A936219A73,   // 1e262, 1e263
    0xFE0EFB53D30DD4D7, 0xED238CD383AA0110, 0x9EC95D1463E8A506, 0xF4363804324A40AA,   // 1e264, 1e265
    0xC67BB4597CE2CE48, 0xB143C6053EDCD0D5, 0xF81AA16FDC1B81DA, 0xDD94B7868E94050A,   // 1e266, 1e267
    0x9B10A4E5E9913128, 0xCA7CF2B4191C8326, 0xC1D4CE1F63F57D72, 0xFD1C2F611F63A3F0,   // 1e268, 1e269
    0xF24A01A73CF2DCCF, 0xBC633B39673C8CEC, 0x976E41088617CA01, 0xD5BE0503E085D813,   // 1e270, 1e271
    0xBD49D14AA79DBC82, 0x4B2D8644D8A74E18, 0xEC9C459D51852BA2, 0xDDF8E7D60ED1219E,   // 1e272, 1e273
    0x93E1AB8252F33B45, 0xCABB90E5C942B503, 0xB8DA1662E7B00A17, 0x3D6A751F3B936243,   // 1e274, 1e275
    0xE7109BFBA19C0C9D, 0x0CC512670A783AD4, 0x906A617D450187E2, 0x27FB2B80668B24C5,   // 1e276, 1e277
    0xB484F9DC9641E9DA, 0xB1F9F660802DEDF6, 0xE1A63853BBD26451, 0x5E7873F8A0396973,   // 1e278, 1e279
    0x8D07E33455637EB2, 0xDB0B487B6423E1E8, 0xB049DC016ABC5E5F, 0x91CE1A9A3D2CDA62,   // 1e280, 1e281
    0xDC5C5301C56B75F7, 0x7641A140CC7810FB, 0x89B9B3E11B6329BA, 0xA9E904C87FCB0A9D,   // 1e282, 1e283
    0xAC2820D9623BF429, 0x546345FA9FBDCD44, 0xD732290FBACAF133, 0xA97C177947AD4095,   // 1e284, 1e285
    0x867F59A9D4BED6C0, 0x49ED8EABCCCC485D, 0xA81F301449EE8C70, 0x5C68F256BFFF5A74,   // 1e286, 1e287
    0xD226FC195C6A2F8C, 0x73832EEC6FFF3111, 0x83585D8FD9C25DB7, 0xC831FD53C5FF7EAB,   // 1e288, 1e289
    0xA42E74F3D032F525, 0xBA3E7CA8B77F5E55, 0xCD3A1230C43FB26F, 0x28CE1BD2E55F35EB,   // 1e290, 1e291
    0x80444B5E7AA7CF85, 0x7980D163CF5B81B3, 0xA0555E361951C366, 0xD7E105BCC332621F,   // 1e292, 1e293
    0xC86AB5C39FA63440, 0x8DD9472BF3FEFAA7, 0xFA856334878FC150, 0xB14F98F6F0FEB951,   // 1e294, 1e295
    0x9C935E00D4B9D8D2, 0x6ED1BF9A569F33D3, 0xC3B8358109E84F07, 0x0A862F80EC4700C8,   // 1e296, 1e297
    0xF4A642E14C6262C8, 0xCD27BB612758C0FA, 0x98E7E9CCCFBD7DBD, 0x8038D51CB897789C,   // 1e298, 1e299
    0xBF21E44003ACDD2C, 0xE0470A63E6BD56C3, 0xEEEA5D5004981478, 0x1858CCFCE06CAC74,   // 1e300, 1e301
    0x95527A5202DF0CCB, 0x0F37801E0C43EBC8, 0xBAA718E68396CFFD, 0xD30560258F54E6BA,   // 1e302, 1e303
    0xE950DF20247C83FD, 0x47C6B82EF32A2069, 0x91D28B7416CDD27E, 0x4CDC331D57FA5441,   // 1e304, 1e305
    0xB6472E511C81471D, 0xE0133FE4ADF8E952, 0xE3D8F9E563A198E5, 0x58180FDDD97723A6,   // 1e306, 1e307
    0x8E679C2F5E44FF8F, 0x570F09EAA7EA7648, 0xB201833B35D63F73, 0x2CD2CC6551E513DA,   // 1e308, 1e309
    0xDE81E40A034BCF4F, 0xF8077F7EA65E58D1, 0x8B112E86420F6191, 0xFB04AFAF27FAF782,   // 1e310, 1e311
    0xADD57A27D29339F6, 0x79C5DB9AF1F9B563, 0xD94AD8B1C7380874, 0x18375281AE7822BC,   // 1e312, 1e313
    0x87CEC76F1C830548, 0x8F2293910D0B15B5, 0xA9C2794AE3A3C69A, 0xB2EB3875504DDB22,   // 1e314, 1e315
    0xD433179D9C8CB841, 0x5FA60692A46151EB, 0x849FEEC281D7F328, 0xDBC7C41BA6BCD333,   // 1e316, 1e317
    0xA5C7EA73224DEFF3, 0x12B9B522906C0800, 0xCF39E50FEAE16BEF, 0xD768226B34870A00,   // 1e318, 1e319
    0x81842F29F2CCE375, 0xE6A1158300D46640, 0xA1E53AF46F801C53, 0x60495AE3C1097FD0,   // 1e320, 1e321
    0xCA5E89B18B602368, 0x385BB19CB14BDFC4, 0xFCF62C1DEE382C42, 0x46729E03DD9ED7B5,   // 1e322, 1e323
    0x9E19DB92B4E31BA9, 0x6C07A2C26A8346D1, 0xC5A05277621BE293, 0xC7098B7305241885,   // 1e324, 1e325
    0xF70867153AA2DB38, 0xB8CBEE4FC66D1EA7, 0x9A65406D44A5C903, 0x737F74F1DC043328,   // 1e326, 1e327
    0xC0FE908895CF3B44, 0x505F522E53053FF2, 0xF13E34AABB430A15, 0x647726B9E7C68FEF,   // 1e328, 1e329
    0x96C6E0EAB509E64D, 0x5ECA783430DC19F5, 0xBC789925624C5FE0, 0xB67D16413D132072,   // 1e330, 1e331
    0xEB96BF6EBADF77D8, 0xE41C5BD18C57E88F, 0x933E37A534CBAAE7, 0x8E91B962F7B6F159,   // 1e332, 1e333
    0xB80DC58E81FE95A1, 0x723627BBB5A4ADB0, 0xE61136F2227E3B09, 0xCEC3B1AAA30DD91C,   // 1e334, 1e335
    0x8FCAC257558EE4E6, 0x213A4F0AA5E8A7B1, 0xB3BD72ED2AF29E1F, 0xA988E2CD4F62D19D,   // 1e336, 1e337
    0xE0ACCFA875AF45A7, 0x93EB1B80A33B8605, 0x8C6C01C9498D8B88, 0xBC72F130660533C3,   // 1e338, 1e339
    0xAF87023B9BF0EE6A, 0xEB8FAD7C7F8680B4, 0xDB68C2CA82ED2A05, 0xA67398DB9F6820E1,   // 1e340, 1e341
    0x892179BE91D43A43, 0x88083F8943A1148C, 0xAB69D82E364948D4, 0x6A0A4F6B948959B0,   // 1e342, 1e343
    0xD6444E39C3DB9B09, 0x848CE34679ABB01C, 0x85EAB0E41A6940E5, 0xF2D80E0C0C0B4E11,   // 1e344, 1e345
    0xA7655D1D2103911F, 0x6F8E118F0F0E2195, 0xD13EB46469447567, 0x4B7195F2D2D1A9FB,   // 1e346, 1e347
];
)GOOSE15";
static constexpr char stdlib_16[]=R"GOOSE16(// The Goose standard library: `vec` (docs/stdlib.md): small vectors as
// plain structs. Elementwise + - * / are the language's (§6.1); the
// scalar * / broadcast too. The functions here combine components. The int aliases are
// i32 because vectors are data (§3.1), and an i32 component widens into an
// i64 index implicitly.

import math;

struct vec2<T> { x: T, y: T }
struct vec3<T> { x: T, y: T, z: T }
struct vec4<T> { x: T, y: T, z: T, w: T }

type float2 = vec2<f32>;
type float3 = vec3<f32>;
type float4 = vec4<f32>;
type double2 = vec2<f64>;
type double3 = vec3<f64>;
type double4 = vec4<f64>;
type int2 = vec2<i32>;
type int3 = vec3<i32>;
type int4 = vec4<i32>;

let float2_0 = float2 { 0.0, 0.0 };
let float2_1 = float2 { 1.0, 1.0 };
let float3_0 = float3 { 0.0, 0.0, 0.0 };
let float3_1 = float3 { 1.0, 1.0, 1.0 };
let float4_0 = float4 { 0.0, 0.0, 0.0, 0.0 };
let float4_1 = float4 { 1.0, 1.0, 1.0, 1.0 };
let double2_0 = double2 { 0.0, 0.0 };
let double2_1 = double2 { 1.0, 1.0 };
let double3_0 = double3 { 0.0, 0.0, 0.0 };
let double3_1 = double3 { 1.0, 1.0, 1.0 };
let double4_0 = double4 { 0.0, 0.0, 0.0, 0.0 };
let double4_1 = double4 { 1.0, 1.0, 1.0, 1.0 };
let int2_0 = int2 { 0, 0 };
let int2_1 = int2 { 1, 1 };
let int3_0 = int3 { 0, 0, 0 };
let int3_1 = int3 { 1, 1, 1 };
let int4_0 = int4 { 0, 0, 0, 0 };
let int4_1 = int4 { 1, 1, 1, 1 };

fn dot<T>(a: vec2<T>, b: vec2<T>) -> T { a.x * b.x + a.y * b.y }
fn dot<T>(a: vec3<T>, b: vec3<T>) -> T { a.x * b.x + a.y * b.y + a.z * b.z }
fn dot<T>(a: vec4<T>, b: vec4<T>) -> T { a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w }

fn cross<T>(a: vec3<T>, b: vec3<T>) -> vec3<T> {
    vec3<T> { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }
}

fn length_sq<T>(v: vec2<T>) -> T { dot(v, v) }
fn length_sq<T>(v: vec3<T>) -> T { dot(v, v) }
fn length_sq<T>(v: vec4<T>) -> T { dot(v, v) }

// Float vectors only: sqrt has f32 and f64 forms.
fn length<T>(v: vec2<T>) -> T { sqrt(length_sq(v)) }
fn length<T>(v: vec3<T>) -> T { sqrt(length_sq(v)) }
fn length<T>(v: vec4<T>) -> T { sqrt(length_sq(v)) }

fn normalize<T>(v: vec2<T>) -> vec2<T> { v / length(v) }
fn normalize<T>(v: vec3<T>) -> vec3<T> { v / length(v) }
fn normalize<T>(v: vec4<T>) -> vec4<T> { v / length(v) }

fn distance<T>(a: vec2<T>, b: vec2<T>) -> T { length(a - b) }
fn distance<T>(a: vec3<T>, b: vec3<T>) -> T { length(a - b) }
fn distance<T>(a: vec4<T>, b: vec4<T>) -> T { length(a - b) }

fn lerp<T>(a: vec2<T>, b: vec2<T>, t: T) -> vec2<T> {
    vec2<T> { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t }
}
fn lerp<T>(a: vec3<T>, b: vec3<T>, t: T) -> vec3<T> {
    vec3<T> { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t }
}
fn lerp<T>(a: vec4<T>, b: vec4<T>, t: T) -> vec4<T> {
    vec4<T> { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t,
              a.w + (b.w - a.w) * t }
}

fn xy<T>(v: vec3<T>) -> vec2<T> { vec2<T> { v.x, v.y } }
fn xy<T>(v: vec4<T>) -> vec2<T> { vec2<T> { v.x, v.y } }
fn xyz<T>(v: vec4<T>) -> vec3<T> { vec3<T> { v.x, v.y, v.z } }
)GOOSE16";
static constexpr EmbeddedFile embedded_stdlib[]={{"base64.goose",stdlib_0,sizeof(stdlib_0)-1},{"binary.goose",stdlib_1,sizeof(stdlib_1)-1},{"csv.goose",stdlib_2,sizeof(stdlib_2)-1},{"dictionary.goose",stdlib_3,sizeof(stdlib_3)-1},{"exception.goose",stdlib_4,sizeof(stdlib_4)-1},{"ffi.goose",stdlib_5,sizeof(stdlib_5)-1},{"json.goose",stdlib_6,sizeof(stdlib_6)-1},{"mat.goose",stdlib_7,sizeof(stdlib_7)-1},{"math.goose",stdlib_8,sizeof(stdlib_8)-1},{"os.goose",stdlib_9,sizeof(stdlib_9)-1},{"quat.goose",stdlib_10,sizeof(stdlib_10)-1},{"regex.goose",stdlib_11,sizeof(stdlib_11)-1},{"slice_pool.goose",stdlib_12,sizeof(stdlib_12)-1},{"slice_pool_internal.goose",stdlib_13,sizeof(stdlib_13)-1},{"slot_pool.goose",stdlib_14,sizeof(stdlib_14)-1},{"std.goose",stdlib_15,sizeof(stdlib_15)-1},{"vec.goose",stdlib_16,sizeof(stdlib_16)-1}};
