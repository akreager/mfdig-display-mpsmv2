#include "wire.hpp"
#include <cstring>

namespace mfdig::panel {
namespace {
constexpr char hexDigits[] = "0123456789ABCDEF";

bool upperHex(char c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F'); }
int hexValue(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}
bool typeChar(char c) { return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); }
bool keyChar(char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); }
bool tokenChar(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
           c == '_' || c == '.' || c == ',' || c == ':' || c == '+' || c == '/' || c == '-';
}
bool digits(string_view s, std::uint32_t max, std::uint32_t& out) {
    if (s.empty() || s.size() > 10) return false;
    std::uint64_t v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        v = v * 10 + unsigned(c - '0');
    }
    if (v > max) return false;
    out = std::uint32_t(v);
    return true;
}
}  // namespace

std::uint16_t crc16(string_view body) {
    std::uint16_t crc = 0xffff;
    for (unsigned char c : body) {
        crc ^= std::uint16_t(c << 8);
        for (int bit = 0; bit < 8; ++bit)
            crc = std::uint16_t((crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0));
    }
    return crc;
}

LineReader::Event LineReader::feed(char byte) {
    if (byte != '\n') {
        if (dropping_) return Event::None;
        if (used_ == sizeof(line_)) {
            dropping_ = true;
            return Event::None;
        }
        line_[used_++] = byte;
        return Event::None;
    }
    const unsigned size = used_;
    used_ = 0;
    if (dropping_) {
        dropping_ = false;
        return Event::Overlong;
    }
    if (size < 8 || line_[size - 6] != ' ' || line_[size - 5] != '*') return Event::Malformed;
    std::uint16_t want = 0;
    for (unsigned i = size - 4; i < size; ++i) {
        if (!upperHex(line_[i])) return Event::Malformed;
        want = std::uint16_t((want << 4) | unsigned(hexValue(line_[i])));
    }
    const unsigned body = size - 6;
    if (crc16({line_, body}) != want) return Event::BadCrc;
    for (unsigned i = 0; i < body; ++i)
        if (line_[i] < ' ' || line_[i] > '~') return Event::Malformed;
    bodySize_ = std::uint8_t(body);
    return Event::Line;
}

bool Frame::parse(string_view body) {
    count = 0;
    auto space = body.find(' ');
    if (space == body.npos || space == 0 || space > 5) return false;
    type = body.substr(0, space);
    for (char c : type)
        if (!typeChar(c)) return false;
    body.remove_prefix(space + 1);
    space = body.find(' ');
    std::uint32_t s;
    if (!digits(body.substr(0, space), 65535, s)) return false;
    seq = std::uint16_t(s);
    if (space == body.npos) return true;
    body.remove_prefix(space + 1);
    while (true) {
        if (count == MaxFields) return false;
        const auto eq = body.find('=');
        if (eq == body.npos || eq == 0 || eq > 6) return false;
        Field field{body.substr(0, eq), {}, false};
        for (char c : field.key)
            if (!keyChar(c)) return false;
        for (unsigned i = 0; i < count; ++i)
            if (fields[i].key == field.key) return false;
        body.remove_prefix(eq + 1);
        std::size_t end;
        if (!body.empty() && body.front() == '"') {
            const auto close = body.find('"', 1);
            if (close == body.npos) return false;
            field.value = body.substr(1, close - 1);
            field.quoted = true;
            end = close + 1;
        } else {
            end = body.find(' ');
            if (end == body.npos) end = body.size();
            field.value = body.substr(0, end);
            if (field.value.empty()) return false;
            for (char c : field.value)
                if (!tokenChar(c)) return false;
        }
        fields[count++] = field;
        if (end == body.size()) return true;
        if (body[end] != ' ' || end + 1 == body.size()) return false;
        body.remove_prefix(end + 1);
    }
}

const Field* Frame::find(string_view key) const {
    for (unsigned i = 0; i < count; ++i)
        if (fields[i].key == key) return &fields[i];
    return nullptr;
}

namespace {
const Field* plain(const Frame& f, string_view key, Got& got) {
    const Field* field = f.find(key);
    if (!field) got = Got::Missing;
    else if (field->quoted) got = Got::Bad;
    else if (field->value == "-") got = Got::Unknown;
    else return field;
    return nullptr;
}
}  // namespace

Got readU32(const Frame& f, string_view key, std::uint32_t max, std::uint32_t& out) {
    Got got = Got::Ok;
    const Field* field = plain(f, key, got);
    if (!field) return got;
    return digits(field->value, max, out) ? Got::Ok : Got::Bad;
}

Got readI32(const Frame& f, string_view key, std::int32_t min, std::int32_t max, std::int32_t& out) {
    Got got = Got::Ok;
    const Field* field = plain(f, key, got);
    if (!field) return got;
    string_view v = field->value;
    const bool negative = !v.empty() && v.front() == '-';
    if (negative) v.remove_prefix(1);
    std::uint32_t magnitude;
    if (!digits(v, 2147483648u, magnitude)) return Got::Bad;
    const std::int64_t value = negative ? -std::int64_t(magnitude) : std::int64_t(magnitude);
    if (value < min || value > max) return Got::Bad;
    out = std::int32_t(value);
    return Got::Ok;
}

Got readHex(const Frame& f, string_view key, std::uint32_t& out) {
    Got got = Got::Ok;
    const Field* field = plain(f, key, got);
    if (!field) return got;
    if (field->value.size() > 8) return Got::Bad;
    std::uint32_t v = 0;
    for (char c : field->value) {
        const int d = hexValue(c);
        if (d < 0) return Got::Bad;
        v = (v << 4) | unsigned(d);
    }
    out = v;
    return Got::Ok;
}

Got readToken(const Frame& f, string_view key, char* out, std::size_t cap) {
    Got got = Got::Ok;
    const Field* field = plain(f, key, got);
    if (!field) return got;
    if (field->value.size() >= cap) return Got::Bad;
    std::memcpy(out, field->value.data(), field->value.size());
    out[field->value.size()] = 0;
    return Got::Ok;
}

Got readText(const Frame& f, string_view key, char* out, std::size_t cap) {
    const Field* field = f.find(key);
    if (!field) return Got::Missing;
    if (!field->quoted) return field->value == "-" ? Got::Unknown : Got::Bad;
    std::size_t n = 0;
    const string_view v = field->value;
    for (std::size_t i = 0; i < v.size(); ++i) {
        char c = v[i];
        if (c == '^') {
            if (++i == v.size()) return Got::Bad;
            switch (v[i]) {
                case 'd': c = char(0xB7); break;
                case 'n': c = char(0x96); break;
                case 'm': c = char(0x97); break;
                case 'o': c = char(0xB0); break;
                case 'e': c = char(0x85); break;
                case '^': c = '^'; break;
                default: return Got::Bad;
            }
        }
        if (n + 1 >= cap) return Got::Bad;
        out[n++] = c;
    }
    out[n] = 0;
    return Got::Ok;
}

Got readClock(const Frame& f, string_view key, bool seconds, std::int32_t& out) {
    Got got = Got::Ok;
    const Field* field = plain(f, key, got);
    if (!field) return got;
    const string_view v = field->value;
    if (v.size() != (seconds ? 6u : 4u)) return Got::Bad;
    std::uint32_t h, m, s = 0;
    if (!digits(v.substr(0, 2), 23, h) || !digits(v.substr(2, 2), 59, m)) return Got::Bad;
    if (seconds && !digits(v.substr(4, 2), 59, s)) return Got::Bad;
    out = std::int32_t(h * 3600 + m * 60 + s);
    return Got::Ok;
}

void Writer::put(char c) {
    if (n_ < MaxBody) buf_[n_++] = c;
    else bad_ = true;
}
void Writer::put(string_view s) {
    for (char c : s) put(c);
}
void Writer::key(string_view k) {
    put(' ');
    put(k);
    put('=');
}
void Writer::begin(string_view type, std::uint16_t seq) {
    n_ = 0;
    bad_ = false;
    put(type);
    put(' ');
    char digitsOut[6];
    unsigned i = sizeof(digitsOut);
    std::uint32_t v = seq;
    do digitsOut[--i] = char('0' + v % 10); while (v /= 10);
    put({digitsOut + i, sizeof(digitsOut) - i});
}
void Writer::token(string_view k, string_view value) {
    key(k);
    if (value.empty()) bad_ = true;
    for (char c : value)
        if (!tokenChar(c)) bad_ = true;
    put(value);
}
void Writer::number(string_view k, std::uint32_t value) {
    key(k);
    char out[10];
    unsigned i = sizeof(out);
    do out[--i] = char('0' + value % 10); while (value /= 10);
    put({out + i, sizeof(out) - i});
}
void Writer::signedNumber(string_view k, std::int32_t value) {
    if (value >= 0) return number(k, std::uint32_t(value));
    key(k);
    put('-');
    std::uint32_t magnitude = std::uint32_t(-(std::int64_t(value)));
    char out[10];
    unsigned i = sizeof(out);
    do out[--i] = char('0' + magnitude % 10); while (magnitude /= 10);
    put({out + i, sizeof(out) - i});
}
void Writer::hex(string_view k, std::uint32_t value) {
    key(k);
    for (int shift = 28; shift >= 0; shift -= 4) put(hexDigits[(value >> shift) & 15]);
}
void Writer::text(string_view k, string_view value) {
    key(k);
    put('"');
    for (char c : value) {
        if (c < ' ' || c > '~' || c == '"' || c == '^') bad_ = true;
        put(c);
    }
    put('"');
}
bool Writer::finish() {
    if (bad_) return false;
    const std::uint16_t crc = crc16({buf_, n_});
    // The body limit leaves room for the trailer.
    buf_[n_++] = ' ';
    buf_[n_++] = '*';
    for (int shift = 12; shift >= 0; shift -= 4) buf_[n_++] = hexDigits[(crc >> shift) & 15];
    buf_[n_++] = '\n';
    return true;
}
}  // namespace mfdig::panel
